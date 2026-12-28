"""Desktop session logic. No Tk widgets, no clipboard, no saved history."""

from __future__ import annotations

import time

from .address import format_copy_value, format_rows
from .proto import (
    ADDR_LEN,
    CMD_ADDR_RSP,
    CMD_CANCEL,
    CMD_ERROR,
    CMD_REQUEST_ADDR,
    CMD_STATUS,
    CMD_STATUS_RSP,
    ST_CANCELLED,
    ST_MALFORMED_BUSY,
    ST_NO_ACCOUNT,
    ST_PENDING,
    ST_READY,
    ST_REJECTED,
    ST_TIMEOUT,
    STATUS_LEN,
    ProtocolError,
    pack_request,
    unpack_report,
)
from .transport import (
    AbsentDevice,
    MissingHidDependency,
    PermissionDenied,
    Transport,
    TransportError,
)

DISCONNECTED = "disconnected"
PERMISSION = "permission_denied"
INCOMPATIBLE = "incompatible"
NO_ACCOUNT = "no_account"
READY = "ready"
PENDING = "pending"
COMPARE = "compare"
MATCHED = "matched"
REJECTED = "rejected"
CANCELLED = "cancelled"
TIMEOUT = "timeout"
ABSENT = "absent"
ERROR = "error"

STATUS_POLL_S = 1.0
STATUS_SILENCE_S = 2.0
WAIT_BOUND_S = 1.0
PENDING_TIMEOUT_S = 30.0
NO_ACCOUNT_MESSAGE = (
    "Load test words on Noir. Never type words here."
)

_IDLE_STATES = (
    DISCONNECTED,
    ABSENT,
    PERMISSION,
    ERROR,
    INCOMPATIBLE,
)


class Companion:
    def __init__(self, transport: Transport) -> None:
        self.transport = transport
        self.state = DISCONNECTED
        self.message = "Connect Noir. If absent, check the USB data cable."
        self.session = 0
        self.request_id = 0
        self._awaiting_id: int | None = None
        self._awaiting_session: int | None = None
        self._addr20: bytes | None = None
        self.copy_enabled = False
        self._next_id = 1
        self.generation: int | None = None
        self._matched_generation: int | None = None
        self._now = 0.0
        self._clock_injected = False
        self._watch_from: float | None = None
        self._last_status_ok: float | None = None
        self._last_poll: float | None = None
        self._copy_pending = False
        self._copy_generation: int | None = None
        self._copy_value: str | None = None
        self._pending_since: float | None = None
        self._cancel_from_id: int | None = None
        self._ignore_late_approval = False

    @property
    def address_rows(self) -> tuple[str, str, str] | None:
        if self._addr20 is None:
            return None
        if self.state not in (COMPARE, MATCHED):
            return None
        return format_rows(self._addr20)

    @property
    def view_address_enabled(self) -> bool:
        return self.state in (READY, REJECTED, CANCELLED, TIMEOUT)

    def _clear_address(self) -> None:
        self._addr20 = None
        self.copy_enabled = False
        self._matched_generation = None

    def _clear_pending(self) -> None:
        self._awaiting_id = None
        self._awaiting_session = None
        self._cancel_from_id = None

    def _stamp(self) -> None:
        if not self._clock_injected:
            self._now = time.monotonic()

    def _reset_watch(self) -> None:
        self.generation = None
        self._watch_from = None
        self._last_status_ok = None
        self._last_poll = None
        self._copy_pending = False
        self._copy_generation = None
        self._copy_value = None

    def _new_request_id(self) -> int:
        rid = self._next_id
        self._next_id = 1 if self._next_id >= 0xFFFF else self._next_id + 1
        return rid

    def _send(self, cmd: int) -> int:
        rid = self._new_request_id()
        self.request_id = rid
        self._awaiting_id = rid
        self._awaiting_session = self.session
        self.transport.send(pack_request(cmd, rid))
        return rid

    def _forget_match(self) -> None:
        self._clear_address()

    def _on_link_loss(self, message: str) -> None:
        self._clear_pending()
        self._forget_match()
        self._copy_pending = False
        self._copy_value = None
        try:
            self.transport.close()
        except Exception:
            pass
        self.state = ERROR
        self.message = message

    def _invalidate_session(self, status: int | None = None) -> None:
        self._forget_match()
        self._copy_pending = False
        self._copy_value = None
        if status == ST_NO_ACCOUNT:
            self.state = NO_ACCOUNT
            self.message = NO_ACCOUNT_MESSAGE
        elif status == ST_READY:
            self.state = READY
            self.message = "Account ready. View address stays hidden until approved."
        elif status == ST_PENDING:
            self.state = PENDING
            self.message = "Hold Center on Noir to share, or press Left to reject"

    def connect(self) -> None:
        self._stamp()
        self.disconnect(keep_message=True)
        self.session += 1
        self._reset_watch()
        self._watch_from = self._now
        try:
            self.transport.connect()
        except AbsentDevice:
            self.state = ABSENT
            self.message = "Noir not found. Check the USB data cable."
            return
        except PermissionDenied:
            self.state = PERMISSION
            self.message = "Permission denied opening Noir HID. Offer Retry after fixing access."
            return
        except MissingHidDependency as exc:
            self.state = ERROR
            self.message = str(exc)
            return
        except TransportError as exc:
            self.state = ERROR
            self.message = str(exc)
            return
        self.state = READY
        self.message = "Connected. Checking device status."
        try:
            self._send(CMD_STATUS)
            self._last_poll = self._now
            self._drain(WAIT_BOUND_S)
        except TransportError as exc:
            self._on_link_loss(str(exc))

    def retry(self) -> None:
        self.connect()

    def disconnect(self, keep_message: bool = False) -> None:
        try:
            self.transport.close()
        except Exception:
            pass
        self.session += 1
        self._clear_pending()
        self._forget_match()
        self._reset_watch()
        self.state = DISCONNECTED
        if not keep_message:
            self.message = "Disconnected. Connect Noir. If absent, check the USB data cable."

    def view_address(self) -> None:
        if not self.view_address_enabled:
            return
        if not self.transport.connected:
            self.disconnect()
            return
        if self._awaiting_id is not None:
            return
        self._forget_match()
        try:
            self._stamp()
            self._ignore_late_approval = False
            self._send(CMD_REQUEST_ADDR)
            self.state = PENDING
            self._pending_since = self._now
            self._set_pending_message()
            self.pump()
        except TransportError as exc:
            self._on_link_loss(str(exc))

    def _set_pending_message(self) -> None:
        remain = self.pending_remaining_s
        if remain is None:
            remain = int(PENDING_TIMEOUT_S)
        self.message = (
            "Hold Center on Noir to share, or press Left to reject. "
            f"{remain}s remaining."
        )

    @property
    def pending_remaining_s(self) -> int | None:
        if self.state != PENDING or self._pending_since is None:
            return None
        left = PENDING_TIMEOUT_S - (self._now - self._pending_since)
        if left < 0:
            left = 0
        return int(left)

    def cancel(self) -> None:
        if self.state != PENDING:
            return
        if not self.transport.connected:
            self.disconnect()
            return
        pending_id = self._awaiting_id
        self._ignore_late_approval = True
        try:
            self._send(CMD_CANCEL)
            self._cancel_from_id = pending_id
            self._drain(WAIT_BOUND_S)
        except TransportError as exc:
            self._on_link_loss(str(exc))

    def mismatch(self) -> None:
        if self.state not in (COMPARE, MATCHED):
            return
        self._forget_match()
        self._clear_pending()
        self.state = READY
        self.message = "Mismatch. Address cleared. Request a fresh comparison."

    def addresses_match(self) -> None:
        if self.state != COMPARE or self._addr20 is None:
            return
        self.copy_enabled = True
        self._matched_generation = self.generation
        self.state = MATCHED
        self.message = "Addresses match. Copy is enabled."

    def copy_address(self) -> str | None:
        if not self.copy_enabled or self._addr20 is None:
            return None
        if not self.transport.connected:
            self._forget_match()
            return None
        if self._awaiting_id is not None:
            return None
        self._stamp()
        self._copy_pending = True
        self._copy_generation = self.generation
        self._copy_value = None
        try:
            self._send(CMD_STATUS)
            self._last_poll = self._now
            self._drain(WAIT_BOUND_S)
        except TransportError as exc:
            self._on_link_loss(str(exc))
            return None
        value = self._copy_value
        self._copy_pending = False
        self._copy_value = None
        if value is None:
            self._forget_match()
            if self.state in (COMPARE, MATCHED):
                self.state = READY
                self.message = "Copy cancelled. Request a fresh comparison."
        return value

    def tick(self, now: float) -> None:
        self._clock_injected = True
        self._now = now
        if not self.transport.connected:
            if self.state not in (DISCONNECTED, ABSENT, PERMISSION, ERROR):
                self.disconnect()
            return
        try:
            self.pump()
        except TransportError as exc:
            self._on_link_loss(str(exc))
            return
        if self.state in _IDLE_STATES:
            return
        anchor = (
            self._last_status_ok
            if self._last_status_ok is not None
            else self._watch_from
        )
        if anchor is not None and (now - anchor) >= STATUS_SILENCE_S:
            self._forget_match()
            self._clear_pending()
            self.state = ERROR
            self.message = "Device status timed out. Offer Retry."
            return
        if self.state == PENDING:
            self._set_pending_message()
        if self._awaiting_id is not None:
            return
        if self.state == PENDING:
            return
        if self._last_poll is None or (now - self._last_poll) >= STATUS_POLL_S:
            try:
                self._send(CMD_STATUS)
                self._last_poll = now
                self.pump()
            except TransportError as exc:
                self._on_link_loss(str(exc))

    def pump(self) -> None:
        if not self.transport.connected:
            if self.state not in (DISCONNECTED, ABSENT, PERMISSION, ERROR):
                self.disconnect()
            return
        while True:
            report = self.transport.recv(0.0)
            if report is None:
                return
            self._handle_report(report)

    def _drain(self, timeout_s: float) -> None:
        self.pump()
        if self._awaiting_id is None or timeout_s <= 0:
            return
        report = self.transport.recv(timeout_s)
        if report is None:
            return
        self._handle_report(report)
        self.pump()

    def _handle_report(self, report: bytes) -> None:
        try:
            parsed = unpack_report(report)
        except ProtocolError as exc:
            if "incompatible" in str(exc):
                self._forget_match()
                self._clear_pending()
                self._copy_pending = False
                self._copy_value = None
                self.state = INCOMPATIBLE
                self.message = "Incompatible firmware. Offer Retry."
                return
            if self.state == PENDING:
                self.message = "Wrong response length. Address not shown."
            return

        req_id = parsed["request_id"]
        id_ok = self._awaiting_id is not None and req_id == self._awaiting_id
        if (
            not id_ok
            and self._cancel_from_id is not None
            and req_id == self._cancel_from_id
        ):
            id_ok = True
        if (
            not id_ok
            or self._awaiting_session != self.session
        ):
            return

        cmd = parsed["cmd"]
        status = parsed["status"]
        payload = parsed["payload"]
        plen = parsed["payload_len"]

        if cmd == CMD_STATUS_RSP:
            self._handle_status(status, payload, plen)
            return

        if cmd == CMD_ADDR_RSP:
            if self._ignore_late_approval:
                return
            if self.state != PENDING:
                self._clear_pending()
                return
            if plen != ADDR_LEN or len(payload) != ADDR_LEN:
                self._clear_pending()
                self._forget_match()
                self.state = READY
                self.message = "Wrong response length. Address rejected."
                return
            self._clear_pending()
            self._addr20 = bytes(payload)
            self.copy_enabled = False
            self._matched_generation = None
            self._pending_since = None
            self.state = COMPARE
            self.message = "Compare all three rows with the wallet"
            return

        if cmd == CMD_ERROR:
            self._clear_pending()
            self._forget_match()
            if status == ST_REJECTED:
                self.state = REJECTED
                self._pending_since = None
                self.message = "Rejected. You may request the address again."
            elif status == ST_CANCELLED:
                self.state = CANCELLED
                self._pending_since = None
                self.message = "Cancelled. You may request the address again."
            elif status == ST_TIMEOUT:
                self.state = TIMEOUT
                self._pending_since = None
                self.message = "Timed out. You may request the address again."
            elif status == ST_NO_ACCOUNT:
                self.state = NO_ACCOUNT
                self.message = NO_ACCOUNT_MESSAGE
            elif status == ST_MALFORMED_BUSY:
                self.state = READY
                self.message = "Device busy or malformed request. Retry View address."
            elif status == ST_PENDING:
                self.state = PENDING
                self.message = "Hold Center on Noir to share, or press Left to reject"
            else:
                self.state = READY
                self.message = "Device returned an error. You may request again."
            return

        # Unexpected response type: ignore the payload, never enable Copy.
        self._clear_pending()
        self._forget_match()
        if self.state in (COMPARE, MATCHED, PENDING):
            self.state = READY
            self.message = "Unexpected device response. Address not shown."

    def _handle_status(self, status: int, payload: bytes, plen: int) -> None:
        self._clear_pending()
        if plen != STATUS_LEN or len(payload) != STATUS_LEN:
            self._forget_match()
            self._copy_pending = False
            self._copy_value = None
            if self.state in (COMPARE, MATCHED):
                self.state = READY
            self.message = "Wrong status length. Address not shown."
            return

        gen = payload[0]
        self._last_status_ok = self._now
        previous = self.generation
        changed = previous is not None and gen != previous
        self.generation = gen

        if self._copy_pending:
            same = (
                status == ST_READY
                and self._copy_generation is not None
                and gen == self._copy_generation
                and self._addr20 is not None
                and self.copy_enabled
            )
            if same:
                self._copy_value = format_copy_value(self._addr20)
            else:
                self._copy_value = None
                self._invalidate_session(status)
            return

        if changed or status == ST_NO_ACCOUNT:
            self._invalidate_session(status)
            if status == ST_NO_ACCOUNT:
                return
            if status == ST_READY:
                return
            if status == ST_PENDING:
                return

        if status == ST_NO_ACCOUNT:
            self._invalidate_session(ST_NO_ACCOUNT)
            return

        if status == ST_READY:
            if (
                self.state in (COMPARE, MATCHED)
                and self._addr20 is not None
                and not changed
            ):
                return
            if self.state in (REJECTED, CANCELLED, TIMEOUT) and not changed:
                return
            self.state = READY
            self.message = "Account ready. View address stays hidden until approved."
            return

        if status == ST_PENDING:
            if self.state != PENDING:
                self._forget_match()
            self.state = PENDING
            self.message = "Hold Center on Noir to share, or press Left to reject"
            return

        if self.state not in (COMPARE, MATCHED):
            self.state = READY
            self.message = "Account ready. View address stays hidden until approved."
