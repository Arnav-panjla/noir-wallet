"""Simulated transport and optional live HID. Tests use simulation only."""

from __future__ import annotations

import os
import select
from pathlib import Path

from .proto import (
    ADDR_LEN,
    CMD_ADDR_RSP,
    CMD_CANCEL,
    CMD_ERROR,
    CMD_REQUEST_ADDR,
    CMD_STATUS,
    CMD_STATUS_RSP,
    LEDGER_VID,
    NOIR_PID,
    NOIR_VID,
    REPORT_LEN,
    ST_CANCELLED,
    ST_MALFORMED_BUSY,
    ST_NO_ACCOUNT,
    ST_NO_PENDING,
    ST_PENDING,
    ST_READY,
    ST_REJECTED,
    ST_TIMEOUT,
    pack_response,
    unpack_report,
)

PUBLIC_TEST_ADDR = bytes.fromhex("f39fd6e51aad88f6f4ce6ab8827279cfffb92266")


class TransportError(Exception):
    """Connect or I/O failure."""


class AbsentDevice(TransportError):
    """No matching Noir device."""


class PermissionDenied(TransportError):
    """OS refused access to the HID node."""


class MissingHidDependency(TransportError):
    """Live HID path has no usable backend."""


class Transport:
    def connect(self) -> None:
        raise NotImplementedError

    def close(self) -> None:
        raise NotImplementedError

    def send(self, report: bytes) -> None:
        raise NotImplementedError

    def recv(self, timeout_s: float = 0.0) -> bytes | None:
        raise NotImplementedError

    @property
    def connected(self) -> bool:
        raise NotImplementedError


class SimulatedTransport(Transport):
    """In-process device that speaks the frozen protocol."""

    def __init__(
        self,
        account_open: bool = True,
        addr20: bytes | None = None,
        absent: bool = False,
        permission_denied: bool = False,
        incompatible: bool = False,
    ) -> None:
        self.account_open = account_open
        self.addr20 = bytes(addr20) if addr20 is not None else PUBLIC_TEST_ADDR
        if len(self.addr20) != ADDR_LEN:
            raise ValueError("simulated address must be 20 bytes")
        self.absent = absent
        self.permission_denied = permission_denied
        self.incompatible = incompatible
        self.generation = 0
        self.drop_replies = False
        self.fail_reads = False
        self.eof = False
        self._connected = False
        self._pending_id: int | None = None
        self._replies: list[bytes] = []
        self._inject: list[bytes] = []
        if self.account_open:
            self.generation = 1

    @property
    def connected(self) -> bool:
        return self._connected

    def connect(self) -> None:
        if self.absent:
            raise AbsentDevice("Noir device not found")
        if self.permission_denied:
            raise PermissionDenied("permission denied")
        self._connected = True
        self._pending_id = None
        self._replies.clear()

    def close(self) -> None:
        self._connected = False
        self._pending_id = None
        self._replies.clear()

    def send(self, report: bytes) -> None:
        if not self._connected:
            raise TransportError("not connected")
        if self.incompatible:
            bad = bytearray(REPORT_LEN)
            bad[0] = 99
            self._replies.append(bytes(bad))
            return
        parsed = unpack_report(report)
        cmd = parsed["cmd"]
        req_id = parsed["request_id"]
        if parsed["payload_len"] != 0:
            self._replies.append(pack_response(CMD_ERROR, req_id, ST_MALFORMED_BUSY))
            return
        if cmd == CMD_STATUS:
            if self._pending_id is not None:
                status = ST_PENDING
            elif self.account_open:
                status = ST_READY
            else:
                status = ST_NO_ACCOUNT
            # Status carries the generation byte only. Never an address.
            self._replies.append(
                pack_response(
                    CMD_STATUS_RSP, req_id, status, bytes([self.generation & 0xFF])
                )
            )
            return
        if cmd == CMD_CANCEL:
            if self._pending_id is None:
                self._replies.append(pack_response(CMD_ERROR, req_id, ST_NO_PENDING))
                return
            pending = self._pending_id
            self._pending_id = None
            self._replies.append(pack_response(CMD_ERROR, pending, ST_CANCELLED))
            return
        if cmd == CMD_REQUEST_ADDR:
            if self._pending_id is not None:
                self._replies.append(pack_response(CMD_ERROR, req_id, ST_MALFORMED_BUSY))
                return
            if not self.account_open:
                self._replies.append(pack_response(CMD_ERROR, req_id, ST_NO_ACCOUNT))
                return
            self._pending_id = req_id
            return
        self._replies.append(pack_response(CMD_ERROR, req_id, ST_MALFORMED_BUSY))

    def recv(self, timeout_s: float = 0.0) -> bytes | None:
        if not self._connected:
            return None
        if self.fail_reads:
            raise TransportError("simulated read failure")
        if self.eof:
            self._connected = False
            raise TransportError("simulated EOF")
        if self.drop_replies:
            self._replies.clear()
            return None
        if self._inject:
            return self._inject.pop(0)
        if self._replies:
            return self._replies.pop(0)
        return None

    def approve(self) -> None:
        if self._pending_id is None:
            return
        req_id = self._pending_id
        self._pending_id = None
        self._replies.append(
            pack_response(CMD_ADDR_RSP, req_id, ST_READY, self.addr20)
        )

    def reject(self) -> None:
        if self._pending_id is None:
            return
        req_id = self._pending_id
        self._pending_id = None
        self._replies.append(pack_response(CMD_ERROR, req_id, ST_REJECTED))

    def timeout(self) -> None:
        if self._pending_id is None:
            return
        req_id = self._pending_id
        self._pending_id = None
        self._replies.append(pack_response(CMD_ERROR, req_id, ST_TIMEOUT))

    def end_session(self) -> None:
        self.account_open = False
        if self._pending_id is not None:
            req_id = self._pending_id
            self._pending_id = None
            self._replies.append(pack_response(CMD_ERROR, req_id, ST_CANCELLED))

    def open_account(self) -> None:
        if not self.account_open:
            self.generation = (self.generation + 1) & 0xFF
        self.account_open = True

    def inject_raw(self, report: bytes) -> None:
        self._inject.append(bytes(report))

    def inject_status_with_payload(self, request_id: int, payload: bytes) -> None:
        """Buggy Status payload used to prove the UI ignores address bytes."""
        self._inject.append(
            pack_response(CMD_STATUS_RSP, request_id, ST_READY, payload)
        )


def _parse_hid_id(uevent_text: str) -> tuple[int, int] | None:
    for line in uevent_text.splitlines():
        if line.startswith("HID_ID="):
            parts = line.split("=", 1)[1].split(":")
            if len(parts) != 3:
                return None
            vid = int(parts[1], 16)
            pid = int(parts[2], 16)
            return vid, pid
    return None


def list_hidraw_nodes() -> list[tuple[Path, int, int]]:
    root = Path("/sys/class/hidraw")
    found: list[tuple[Path, int, int]] = []
    if not root.is_dir():
        return found
    for node in sorted(root.iterdir()):
        uevent = node / "device" / "uevent"
        if not uevent.is_file():
            continue
        ids = _parse_hid_id(uevent.read_text(encoding="utf-8", errors="replace"))
        if ids is None:
            continue
        found.append((Path("/dev") / node.name, ids[0], ids[1]))
    return found


def find_noir_hidraw() -> Path:
    matches: list[Path] = []
    for path, vid, pid in list_hidraw_nodes():
        if vid == LEDGER_VID:
            continue
        if vid == NOIR_VID and pid == NOIR_PID:
            matches.append(path)
    if not matches:
        raise AbsentDevice("Noir device not found")
    return matches[0]


class HidrawTransport(Transport):
    """Linux hidraw backend. Opens only VID 0x1209 PID 0x4E4B."""

    def __init__(self) -> None:
        self._fd: int | None = None

    @property
    def connected(self) -> bool:
        return self._fd is not None

    def connect(self) -> None:
        path = find_noir_hidraw()
        try:
            fd = os.open(path, os.O_RDWR | os.O_NONBLOCK)
        except PermissionError as exc:
            raise PermissionDenied("permission denied") from exc
        except FileNotFoundError as exc:
            raise AbsentDevice("Noir device not found") from exc
        self._fd = fd

    def close(self) -> None:
        if self._fd is not None:
            os.close(self._fd)
            self._fd = None

    def send(self, report: bytes) -> None:
        if self._fd is None:
            raise TransportError("not connected")
        if len(report) != REPORT_LEN:
            raise TransportError("wrong report length")
        # Linux hidraw requires a report-ID prefix even when the ID is 0.
        frame = b"\x00" + report
        written = os.write(self._fd, frame)
        if written != len(frame):
            raise TransportError("short HID write")

    def recv(self, timeout_s: float = 0.0) -> bytes | None:
        if self._fd is None:
            return None
        ready, _, _ = select.select([self._fd], [], [], timeout_s)
        if not ready:
            return None
        data = os.read(self._fd, REPORT_LEN + 1)
        if not data:
            self.close()
            raise TransportError("HID EOF")
        if len(data) == REPORT_LEN + 1 and data[0] == 0:
            data = data[1:]
        if len(data) != REPORT_LEN:
            return data
        return data


class HidApiTransport(Transport):
    """Optional cython-hidapi / hid binding if already installed."""

    def __init__(self, hid_mod) -> None:
        self._hid = hid_mod
        self._dev = None

    @property
    def connected(self) -> bool:
        return self._dev is not None

    def connect(self) -> None:
        devices = list(self._hid.enumerate(NOIR_VID, NOIR_PID))
        chosen = None
        for info in devices:
            vid = int(info.get("vendor_id", 0))
            pid = int(info.get("product_id", 0))
            if vid == LEDGER_VID:
                continue
            if vid == NOIR_VID and pid == NOIR_PID:
                chosen = info
                break
        if chosen is None:
            raise AbsentDevice("Noir device not found")
        dev = self._hid.device()
        try:
            if chosen.get("path"):
                dev.open_path(chosen["path"])
            else:
                dev.open(NOIR_VID, NOIR_PID)
        except OSError as exc:
            raise PermissionDenied("permission denied") from exc
        self._dev = dev

    def close(self) -> None:
        if self._dev is not None:
            self._dev.close()
            self._dev = None

    def send(self, report: bytes) -> None:
        if self._dev is None:
            raise TransportError("not connected")
        payload = report
        # hidapi write() prefixes a report-id byte.
        written = self._dev.write(b"\x00" + payload)
        if written < REPORT_LEN:
            raise TransportError("short HID write")

    def recv(self, timeout_s: float = 0.0) -> bytes | None:
        if self._dev is None:
            return None
        timeout_ms = max(0, int(timeout_s * 1000))
        data = self._dev.read(REPORT_LEN, timeout_ms)
        if not data:
            return None
        raw = bytes(data)
        if len(raw) == REPORT_LEN + 1 and raw[0] == 0:
            raw = raw[1:]
        return raw


def live_backend_name() -> str:
    try:
        import hid  # type: ignore

        return "hid"
    except ImportError:
        pass
    if Path("/sys/class/hidraw").is_dir():
        return "hidraw"
    return "none"


def open_live_transport() -> Transport:
    try:
        import hid  # type: ignore

        return HidApiTransport(hid)
    except ImportError:
        pass
    if os.name == "posix" and Path("/sys/class/hidraw").is_dir():
        return HidrawTransport()
    raise MissingHidDependency(
        "Live HID needs a Python hid binding or Linux hidraw. "
        "Simulated transport remains available for UI tests."
    )
