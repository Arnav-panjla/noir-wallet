"""Desktop companion tests. No hardware and no display required."""

from __future__ import annotations

import sys
import unittest
from pathlib import Path
from unittest.mock import MagicMock, patch

ROOT = Path(__file__).resolve().parents[1]
if str(ROOT) not in sys.path:
    sys.path.insert(0, str(ROOT))

from noir_companion.address import format_copy_value, format_rows
from noir_companion.controller import (
    CANCELLED,
    COMPARE,
    DISCONNECTED,
    ERROR,
    INCOMPATIBLE,
    MATCHED,
    NO_ACCOUNT,
    PENDING,
    READY,
    Companion,
)
from noir_companion.ui import CompanionApp, safe_focus_action, visible_actions
from noir_companion.proto import (
    ADDR_LEN,
    CMD_ADDR_RSP,
    CMD_ERROR,
    CMD_STATUS_RSP,
    LEDGER_VID,
    NOIR_PID,
    NOIR_VID,
    REPORT_LEN,
    ST_READY,
    VERSION,
    pack_response,
)

import tkinter as tk
from noir_companion.transport import (
    PUBLIC_TEST_ADDR,
    HidApiTransport,
    HidrawTransport,
    SimulatedTransport,
)

LEADING_ZERO_ADDR = bytes.fromhex("000102030405060708090a0b0c0d0e0f10111213")


class FormatTests(unittest.TestCase):
    def test_leading_zero_address_formatting(self):
        rows = format_rows(LEADING_ZERO_ADDR)
        self.assertEqual(rows[0], "0x000102030405")
        self.assertEqual(rows[1], "060708090a0b0c")
        self.assertEqual(rows[2], "0d0e0f10111213")
        self.assertEqual([len(r) for r in rows], [14, 14, 14])
        self.assertEqual(format_copy_value(LEADING_ZERO_ADDR), "0x" + LEADING_ZERO_ADDR.hex())

    def test_public_vector_fourteen_split(self):
        rows = format_rows(PUBLIC_TEST_ADDR)
        value = "0x" + PUBLIC_TEST_ADDR.hex()
        self.assertEqual(rows, (value[0:14], value[14:28], value[28:42]))
        self.assertEqual([len(r) for r in rows], [14, 14, 14])
        self.assertTrue(all(c in "0123456789abcdefx" for row in rows for c in row))


class CompanionTests(unittest.TestCase):
    def _ready(self, addr=PUBLIC_TEST_ADDR):
        transport = SimulatedTransport(account_open=True, addr20=addr)
        companion = Companion(transport)
        companion.connect()
        return transport, companion

    def _ready_clocked(self, addr=PUBLIC_TEST_ADDR):
        transport = SimulatedTransport(account_open=True, addr20=addr)
        companion = Companion(transport)
        companion.tick(0.0)
        companion.connect()
        return transport, companion

    def test_status_then_request_then_approved_address(self):
        transport, companion = self._ready()
        self.assertEqual(companion.state, READY)
        self.assertIsNone(companion.address_rows)
        companion.view_address()
        self.assertEqual(companion.state, PENDING)
        self.assertIsNone(companion.address_rows)
        transport.approve()
        companion.pump()
        self.assertEqual(companion.state, COMPARE)
        self.assertEqual(companion.address_rows, format_rows(PUBLIC_TEST_ADDR))
        self.assertFalse(companion.copy_enabled)

    def test_wrong_response_length_rejected(self):
        transport, companion = self._ready()
        companion.view_address()
        req = companion.request_id
        transport.inject_raw(pack_response(CMD_ADDR_RSP, req, ST_READY, b"\x11" * 19))
        companion.pump()
        self.assertIsNone(companion.address_rows)
        self.assertFalse(companion.copy_enabled)
        self.assertNotEqual(companion.state, COMPARE)
        self.assertIn("length", companion.message.lower())

    def test_response_request_id_mismatch_ignored(self):
        transport, companion = self._ready()
        companion.view_address()
        wrong = (companion.request_id + 7) & 0xFFFF
        transport.inject_raw(
            pack_response(CMD_ADDR_RSP, wrong, ST_READY, PUBLIC_TEST_ADDR)
        )
        companion.pump()
        self.assertEqual(companion.state, PENDING)
        self.assertIsNone(companion.address_rows)
        transport.approve()
        companion.pump()
        self.assertEqual(companion.state, COMPARE)

    def test_copy_gated_until_addresses_match(self):
        transport, companion = self._ready()
        companion.view_address()
        transport.approve()
        companion.pump()
        self.assertEqual(companion.state, COMPARE)
        self.assertFalse(companion.copy_enabled)
        self.assertIsNone(companion.copy_address())
        companion.addresses_match()
        self.assertEqual(companion.state, MATCHED)
        self.assertTrue(companion.copy_enabled)
        copied = companion.copy_address()
        self.assertIsNotNone(copied)
        self.assertEqual(len(copied), 42)

    def test_mismatch_clears_address_and_copy_permission(self):
        transport, companion = self._ready()
        companion.view_address()
        transport.approve()
        companion.pump()
        companion.addresses_match()
        self.assertTrue(companion.copy_enabled)
        companion.mismatch()
        self.assertIsNone(companion.address_rows)
        self.assertFalse(companion.copy_enabled)
        self.assertIsNone(companion.copy_address())
        self.assertEqual(companion.state, READY)

    def test_reconnect_requires_fresh_comparison(self):
        transport, companion = self._ready()
        companion.view_address()
        transport.approve()
        companion.pump()
        companion.addresses_match()
        self.assertTrue(companion.copy_enabled)
        companion.disconnect()
        self.assertIsNone(companion.address_rows)
        self.assertFalse(companion.copy_enabled)
        companion.connect()
        self.assertEqual(companion.state, READY)
        self.assertIsNone(companion.address_rows)
        self.assertFalse(companion.copy_enabled)
        companion.view_address()
        transport.approve()
        companion.pump()
        self.assertEqual(companion.state, COMPARE)
        self.assertFalse(companion.copy_enabled)
        self.assertIsNone(companion.copy_address())

    def test_copied_value_length_42(self):
        transport, companion = self._ready(LEADING_ZERO_ADDR)
        companion.view_address()
        transport.approve()
        companion.pump()
        companion.addresses_match()
        copied = companion.copy_address()
        self.assertEqual(copied, "0x000102030405060708090a0b0c0d0e0f10111213")
        self.assertEqual(len(copied), 42)
        self.assertEqual(copied, copied.lower())

    def test_status_never_displays_address_even_with_buggy_payload(self):
        transport, companion = self._ready()
        # Force a Status wait, then inject a Status reply that carries 20 bytes.
        companion._send(0x01)
        companion.state = READY
        companion._clear_address()
        transport.inject_status_with_payload(companion.request_id, PUBLIC_TEST_ADDR)
        companion.pump()
        self.assertIsNone(companion.address_rows)
        self.assertFalse(companion.copy_enabled)
        self.assertNotEqual(companion.state, COMPARE)

    def test_no_account_disables_view(self):
        transport = SimulatedTransport(account_open=False)
        companion = Companion(transport)
        companion.connect()
        self.assertEqual(companion.state, NO_ACCOUNT)
        self.assertFalse(companion.view_address_enabled)

    def test_stale_copy_after_end_session_is_disabled(self):
        """Approve, match, end the device session, pump: Copy must die."""
        transport, companion = self._ready_clocked()
        companion.view_address()
        transport.approve()
        companion.pump()
        companion.addresses_match()
        self.assertTrue(companion.copy_enabled)
        transport.end_session()
        companion.pump()
        self.assertIsNone(companion.copy_address())
        companion.tick(1.0)
        self.assertFalse(companion.copy_enabled)
        self.assertIsNone(companion.address_rows)
        self.assertIsNone(companion.copy_address())

    def test_open_account_after_connect_enables_view(self):
        """Connect while Home/no-account is displayed, then open the account."""
        transport = SimulatedTransport(account_open=False)
        companion = Companion(transport)
        companion.tick(0.0)
        companion.connect()
        self.assertEqual(companion.state, NO_ACCOUNT)
        self.assertFalse(companion.view_address_enabled)
        transport.open_account()
        companion.tick(1.0)
        self.assertTrue(companion.view_address_enabled)
        self.assertEqual(companion.state, READY)
        companion.tick(2.0)
        self.assertTrue(companion.view_address_enabled)

    def test_reopen_between_polls_invalidates_match(self):
        transport, companion = self._ready_clocked()
        companion.view_address()
        transport.approve()
        companion.pump()
        companion.addresses_match()
        self.assertTrue(companion.copy_enabled)
        transport.end_session()
        transport.open_account()
        self.assertIsNone(companion.copy_address())
        companion.tick(1.0)
        self.assertFalse(companion.copy_enabled)
        self.assertIsNone(companion.address_rows)
        self.assertEqual(companion.state, READY)

    def test_copy_during_session_gap_writes_nothing(self):
        transport, companion = self._ready_clocked()
        companion.view_address()
        transport.approve()
        companion.pump()
        companion.addresses_match()
        transport.end_session()
        self.assertIsNone(companion.copy_address())
        self.assertFalse(companion.copy_enabled)

    def test_missing_replies_never_enable_copy(self):
        transport, companion = self._ready()
        companion.view_address()
        transport.approve()
        companion.pump()
        companion.addresses_match()
        transport.drop_replies = True
        self.assertIsNone(companion.copy_address())
        self.assertFalse(companion.copy_enabled)

    def test_wrong_ids_never_enable_copy(self):
        transport, companion = self._ready()
        companion.view_address()
        wrong = (companion.request_id + 3) & 0xFFFF
        transport.inject_raw(
            pack_response(CMD_ADDR_RSP, wrong, ST_READY, PUBLIC_TEST_ADDR)
        )
        companion.pump()
        self.assertFalse(companion.copy_enabled)
        self.assertNotEqual(companion.state, COMPARE)

    def test_unexpected_response_types_never_enable_copy(self):
        transport, companion = self._ready()
        companion.view_address()
        transport.approve()
        companion.pump()
        companion.addresses_match()
        companion._send(0x01)
        transport.inject_raw(
            pack_response(CMD_ERROR, companion.request_id, ST_READY)
        )
        companion.pump()
        self.assertFalse(companion.copy_enabled)
        self.assertIsNone(companion.copy_address())

    def test_failed_reads_never_enable_copy(self):
        transport, companion = self._ready()
        companion.view_address()
        transport.approve()
        companion.pump()
        companion.addresses_match()
        transport.fail_reads = True
        companion.tick(1.0)
        self.assertFalse(companion.copy_enabled)
        self.assertIsNone(companion.address_rows)
        self.assertEqual(companion.state, ERROR)

    def test_version_mismatch_is_incompatible_firmware(self):
        transport = SimulatedTransport(account_open=True, incompatible=True)
        companion = Companion(transport)
        companion.connect()
        self.assertEqual(companion.state, INCOMPATIBLE)
        self.assertFalse(companion.copy_enabled)
        self.assertFalse(companion.view_address_enabled)
        self.assertIn("incompatible", companion.message.lower())

    def test_status_poll_does_not_replace_approval_id(self):
        transport, companion = self._ready_clocked()
        companion.view_address()
        pending_id = companion.request_id
        companion.tick(1.0)
        self.assertEqual(companion.request_id, pending_id)
        self.assertEqual(companion.state, PENDING)
        transport.approve()
        companion.pump()
        self.assertEqual(companion.state, COMPARE)

    def test_status_silence_forgets_match(self):
        transport, companion = self._ready_clocked()
        companion.view_address()
        transport.approve()
        companion.pump()
        companion.addresses_match()
        transport.drop_replies = True
        companion.tick(1.0)
        companion.tick(3.0)
        self.assertFalse(companion.copy_enabled)
        self.assertIsNone(companion.address_rows)

    def test_protocol_version_is_two(self):
        self.assertEqual(VERSION, 2)

    def test_hidraw_write_prefixes_report_id(self):
        transport = HidrawTransport()
        transport._fd = 7
        frame = bytes(REPORT_LEN)
        with patch("noir_companion.transport.os.write", return_value=REPORT_LEN + 1) as write:
            transport.send(frame)
        write.assert_called_once()
        written = write.call_args[0][1]
        self.assertEqual(written[0], 0)
        self.assertEqual(written[1:], frame)
        self.assertEqual(len(written), REPORT_LEN + 1)

    def test_hidapi_write_prefixes_report_id(self):
        hid_mod = MagicMock()
        device = MagicMock()
        device.write.return_value = REPORT_LEN + 1
        transport = HidApiTransport(hid_mod)
        transport._dev = device
        frame = bytes(REPORT_LEN)
        transport.send(frame)
        device.write.assert_called_once_with(b"\x00" + frame)

    def test_live_identity_constants(self):
        self.assertEqual(NOIR_VID, 0x1209)
        self.assertEqual(NOIR_PID, 0x4E4B)
        self.assertEqual(LEDGER_VID, 0x2C97)
        self.assertNotEqual(NOIR_VID, LEDGER_VID)

    def test_controller_has_no_secret_fields(self):
        _, companion = self._ready()
        names = set(dir(companion))
        for banned in ("seed", "mnemonic", "passcode", "private_key", "pin"):
            self.assertNotIn(banned, names)

    def test_cancel_ignores_late_approval(self):
        transport, companion = self._ready()
        companion.view_address()
        pending_id = companion.request_id
        companion.cancel()
        self.assertEqual(companion.state, CANCELLED)
        self.assertIsNone(companion.address_rows)
        transport.inject_raw(
            pack_response(CMD_ADDR_RSP, pending_id, ST_READY, PUBLIC_TEST_ADDR)
        )
        companion.pump()
        self.assertEqual(companion.state, CANCELLED)
        self.assertIsNone(companion.address_rows)
        self.assertFalse(companion.copy_enabled)

    def test_mismatch_requires_new_approval(self):
        transport, companion = self._ready()
        companion.view_address()
        transport.approve()
        companion.pump()
        companion.mismatch()
        self.assertEqual(companion.state, READY)
        self.assertIsNone(companion.address_rows)
        self.assertFalse(companion.copy_enabled)
        companion.addresses_match()
        self.assertEqual(companion.state, READY)
        self.assertFalse(companion.copy_enabled)
        companion.view_address()
        self.assertEqual(companion.state, PENDING)
        self.assertIsNone(companion.address_rows)
        transport.approve()
        companion.pump()
        self.assertEqual(companion.state, COMPARE)

    def test_pending_shows_remaining_time(self):
        transport, companion = self._ready_clocked()
        companion.view_address()
        self.assertEqual(companion.state, PENDING)
        self.assertIn("remaining", companion.message.lower())
        companion.tick(1.0)
        self.assertEqual(companion.pending_remaining_s, 29)
        self.assertIn("29s remaining", companion.message)

    def test_waiting_for_account_asks_to_load_words_on_noir(self):
        transport = SimulatedTransport(account_open=False)
        companion = Companion(transport)
        companion.connect()
        self.assertEqual(companion.state, NO_ACCOUNT)
        self.assertIn("Load test words on Noir", companion.message)
        self.assertEqual(visible_actions(companion), ())


class DesktopUiTests(unittest.TestCase):
    def setUp(self):
        self.root = tk.Tk()
        self.root.withdraw()

    def tearDown(self):
        try:
            self.root.destroy()
        except tk.TclError:
            pass

    def _app(self, account_open=True, addr=PUBLIC_TEST_ADDR):
        transport = SimulatedTransport(account_open=account_open, addr20=addr)
        companion = Companion(transport)
        app = CompanionApp(self.root, companion, live=False)
        return transport, companion, app

    def _packed_labels(self, app):
        labels = []
        for child in app.buttons.pack_slaves():
            labels.append(child.cget("text"))
        return labels

    def test_state_specific_actions(self):
        transport, companion, app = self._app()
        self.assertEqual(self._packed_labels(app), ["Connect Noir"])
        companion.connect()
        app.refresh()
        self.assertEqual(self._packed_labels(app), ["View address"])
        companion.view_address()
        app.refresh()
        self.assertEqual(self._packed_labels(app), ["Cancel"])
        self.assertIn("remaining", companion.message.lower())
        transport.approve()
        companion.pump()
        app.refresh()
        self.assertEqual(self._packed_labels(app), ["Mismatch", "Addresses match"])
        companion.addresses_match()
        app.refresh()
        self.assertEqual(self._packed_labels(app), ["Mismatch", "Copy address"])

    def test_waiting_account_shows_load_words_and_no_actions(self):
        _, companion, app = self._app(account_open=False)
        companion.connect()
        app.refresh()
        self.assertEqual(companion.state, NO_ACCOUNT)
        self.assertIn("Load test words on Noir", app.status.get())
        self.assertEqual(self._packed_labels(app), [])

    def test_focus_never_lands_on_addresses_match(self):
        transport, companion, app = self._app()
        companion.connect()
        companion.view_address()
        transport.approve()
        companion.pump()
        app.refresh()
        self.assertEqual(visible_actions(companion), ("mismatch", "match"))
        self.assertEqual(safe_focus_action(visible_actions(companion)), "mismatch")
        self.root.deiconify()
        app.refresh()
        self.root.update()
        self.assertIs(self.root.focus_get(), app.btn_mismatch)
        self.assertIsNot(self.root.focus_get(), app.btn_match)

    def test_keyboard_navigation_between_compare_actions(self):
        transport, companion, app = self._app()
        companion.connect()
        companion.view_address()
        transport.approve()
        companion.pump()
        app.refresh()
        self.root.deiconify()
        app.btn_mismatch.focus_force()
        self.root.update()
        nxt = app.btn_mismatch.tk_focusNext()
        self.assertIs(nxt, app.btn_match)
        nxt.focus_force()
        self.root.update()
        self.assertIs(self.root.focus_get(), app.btn_match)
        app.btn_match.invoke()
        app.refresh()
        self.assertEqual(companion.state, MATCHED)
        self.assertEqual(self._packed_labels(app), ["Mismatch", "Copy address"])
        self.root.update()
        self.assertIs(self.root.focus_get(), app.btn_mismatch)
        self.assertIsNot(self.root.focus_get(), app.btn_match)
        self.assertEqual(safe_focus_action(visible_actions(companion)), "mismatch")

    def test_copy_only_after_match_and_copied_after_clipboard_write(self):
        transport, companion, app = self._app()
        companion.connect()
        companion.view_address()
        transport.approve()
        companion.pump()
        app.refresh()
        self.assertNotIn("Copy address", self._packed_labels(app))
        app.on_copy()
        self.assertNotEqual(companion.message, "Copied")
        companion.addresses_match()
        app.refresh()
        app.on_copy()
        self.assertEqual(companion.message, "Copied")
        copied = self.root.clipboard_get()
        self.assertEqual(copied, "0x" + PUBLIC_TEST_ADDR.hex())
        self.assertEqual(len(copied), 42)
        self.assertNotIn("\n", copied)

    def test_copied_not_shown_when_clipboard_write_fails(self):
        transport, companion, app = self._app()
        companion.connect()
        companion.view_address()
        transport.approve()
        companion.pump()
        companion.addresses_match()
        app.refresh()

        def boom(*_args, **_kwargs):
            raise tk.TclError("clipboard unavailable")

        with patch.object(app.root, "clipboard_append", side_effect=boom):
            app.on_copy()
        self.assertNotEqual(companion.message, "Copied")
        self.assertIn("Clipboard write failed", companion.message)

    def test_leading_zero_rows_stay_fourteen_characters(self):
        transport, companion, app = self._app(addr=LEADING_ZERO_ADDR)
        companion.connect()
        companion.view_address()
        transport.approve()
        companion.pump()
        app.refresh()
        self.assertEqual(app.row1.get(), "0x000102030405")
        self.assertEqual(app.row2.get(), "060708090a0b0c")
        self.assertEqual(app.row3.get(), "0d0e0f10111213")
        self.assertEqual(
            [len(app.row1.get()), len(app.row2.get()), len(app.row3.get())],
            [14, 14, 14],
        )

    def test_long_error_message_does_not_break_refresh(self):
        _, companion, app = self._app()
        companion.state = ERROR
        companion.message = (
            "Device status timed out while waiting for a reply from Noir. "
            "Check the USB data cable, confirm the desktop still has HID "
            "permission, then offer Retry. " * 4
        )
        app.refresh()
        self.assertEqual(app.status.get(), companion.message)
        self.assertEqual(self._packed_labels(app), ["Retry"])
        self.assertGreater(len(companion.message), 120)

    def test_disconnected_action_is_connect(self):
        _, companion, app = self._app()
        self.assertEqual(companion.state, DISCONNECTED)
        self.assertEqual(visible_actions(companion), ("connect",))
        self.assertEqual(self._packed_labels(app), ["Connect Noir"])


if __name__ == "__main__":
    unittest.main()
