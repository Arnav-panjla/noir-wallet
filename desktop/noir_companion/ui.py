"""Single-pane Tkinter window. Clipboard writes only on Copy address."""

from __future__ import annotations

import time
import tkinter as tk
from tkinter import font as tkfont

from .controller import (
    ABSENT,
    CANCELLED,
    COMPARE,
    DISCONNECTED,
    ERROR,
    INCOMPATIBLE,
    MATCHED,
    NO_ACCOUNT,
    PENDING,
    PERMISSION,
    READY,
    REJECTED,
    TIMEOUT,
    Companion,
)
from .transport import SimulatedTransport, open_live_transport

FAILED_STATES = (ABSENT, PERMISSION, ERROR, INCOMPATIBLE)
RETRYABLE_READY = (READY, REJECTED, CANCELLED, TIMEOUT)


def visible_actions(companion: Companion) -> tuple[str, ...]:
    """Actions for the current desktop step only."""
    state = companion.state
    if state == DISCONNECTED:
        return ("connect",)
    if state in FAILED_STATES:
        return ("retry",)
    if state == NO_ACCOUNT:
        return ()
    if state in RETRYABLE_READY and companion.view_address_enabled:
        return ("view",)
    if state == PENDING:
        return ("cancel",)
    if state == COMPARE:
        return ("mismatch", "match")
    if state == MATCHED:
        return ("mismatch", "copy")
    return ()


def safe_focus_action(actions: tuple[str, ...]) -> str | None:
    """Next safe action. Never automatically choose Addresses match."""
    for name in actions:
        if name != "match":
            return name
    return None


class CompanionApp:
    def __init__(self, root: tk.Tk, companion: Companion, live: bool) -> None:
        self.root = root
        self.companion = companion
        self.live = live
        self._shown_actions: tuple[str, ...] | None = None
        self._last_state: str | None = None
        root.title("Noir V0")
        root.resizable(False, False)

        mono = tkfont.Font(family="monospace", size=12)
        self.status = tk.StringVar()
        self.row1 = tk.StringVar()
        self.row2 = tk.StringVar()
        self.row3 = tk.StringVar()

        header = tk.Frame(root, padx=12, pady=8)
        header.pack(fill="x")
        tk.Label(header, text="Noir V0", font=("sans-serif", 14, "bold")).pack(
            side="left"
        )
        self.conn_label = tk.Label(header, text="Disconnected")
        self.conn_label.pack(side="right")

        meta = tk.Frame(root, padx=12)
        meta.pack(fill="x")
        tk.Label(meta, text="Test account 1").pack(side="left")
        tk.Label(meta, text="Ethereum").pack(side="right")
        tk.Label(root, text="m/44'/60'/0'/0/0", padx=12).pack(anchor="w")

        tk.Label(root, textvariable=self.status, wraplength=420, justify="left", padx=12).pack(
            anchor="w", pady=(8, 4)
        )

        addr = tk.Frame(root, padx=24, pady=4)
        addr.pack(anchor="w")
        for var in (self.row1, self.row2, self.row3):
            tk.Label(addr, textvariable=var, font=mono, width=16, anchor="w").pack(
                anchor="w"
            )

        self.buttons = tk.Frame(root, padx=12, pady=10)
        self.buttons.pack(fill="x")
        self.btn_connect = tk.Button(
            self.buttons, text="Connect Noir", command=self.on_connect
        )
        self.btn_retry = tk.Button(self.buttons, text="Retry", command=self.on_retry)
        self.btn_view = tk.Button(
            self.buttons, text="View address", command=self.on_view
        )
        self.btn_cancel = tk.Button(self.buttons, text="Cancel", command=self.on_cancel)
        self.btn_mismatch = tk.Button(
            self.buttons, text="Mismatch", command=self.on_mismatch
        )
        self.btn_match = tk.Button(
            self.buttons, text="Addresses match", command=self.on_match
        )
        self.btn_copy = tk.Button(
            self.buttons, text="Copy address", command=self.on_copy
        )
        self._action_buttons = {
            "connect": self.btn_connect,
            "retry": self.btn_retry,
            "view": self.btn_view,
            "cancel": self.btn_cancel,
            "mismatch": self.btn_mismatch,
            "match": self.btn_match,
            "copy": self.btn_copy,
        }

        self.refresh()
        self.root.after(50, self._tick)

    def _tick(self) -> None:
        try:
            self.companion.tick(time.monotonic())
            self.refresh()
        except Exception as exc:
            try:
                self.companion._on_link_loss(str(exc))
            except Exception:
                pass
            try:
                self.refresh()
            except Exception:
                pass
        self.root.after(50, self._tick)

    def on_connect(self) -> None:
        try:
            if self.live:
                try:
                    self.companion.transport.close()
                except Exception:
                    pass
                self.companion.transport = open_live_transport()
            self.companion.connect()
        except Exception as exc:
            self.companion.state = "error"
            self.companion.message = str(exc)
        self.refresh()

    def on_retry(self) -> None:
        self.on_connect()

    def on_view(self) -> None:
        try:
            self.companion.view_address()
        except Exception as exc:
            self.companion.message = str(exc)
        self.refresh()

    def on_cancel(self) -> None:
        try:
            self.companion.cancel()
        except Exception as exc:
            self.companion.message = str(exc)
        self.refresh()

    def on_mismatch(self) -> None:
        self.companion.mismatch()
        self.refresh()

    def on_match(self) -> None:
        self.companion.addresses_match()
        self.refresh()

    def on_copy(self) -> None:
        try:
            value = self.companion.copy_address()
        except Exception:
            value = None
        if value is None:
            self.refresh()
            return
        copied = False
        try:
            self.root.clipboard_clear()
            self.root.clipboard_append(value)
            self.root.update_idletasks()
            copied = self.root.clipboard_get() == value
        except Exception:
            copied = False
        if copied:
            self.companion.message = "Copied"
        else:
            self.companion.message = (
                "Clipboard write failed. Existing clipboard left unchanged."
            )
        self.refresh()

    def _apply_actions(self, actions: tuple[str, ...], state_changed: bool) -> None:
        if actions != self._shown_actions:
            for btn in self._action_buttons.values():
                btn.pack_forget()
            for name in actions:
                self._action_buttons[name].pack(side="left", padx=3)
            self._shown_actions = actions
        for name, btn in self._action_buttons.items():
            btn.config(state="normal" if name in actions else "disabled")
        visible_widgets = [self._action_buttons[name] for name in actions]
        try:
            focused = self.root.focus_get()
        except tk.TclError:
            focused = None
        if state_changed or focused not in visible_widgets:
            focus = safe_focus_action(actions)
            if focus is not None:
                self._action_buttons[focus].focus_set()

    def refresh(self) -> None:
        c = self.companion
        connected = c.transport.connected and c.state not in (
            DISCONNECTED,
            ABSENT,
            PERMISSION,
            ERROR,
            INCOMPATIBLE,
        )
        self.conn_label.config(text="Connected" if connected else "Disconnected")
        self.status.set(c.message)
        rows = c.address_rows
        if rows is None:
            self.row1.set("")
            self.row2.set("")
            self.row3.set("")
        else:
            self.row1.set(rows[0])
            self.row2.set(rows[1])
            self.row3.set(rows[2])

        actions = visible_actions(c)
        state_changed = c.state != self._last_state
        self._apply_actions(actions, state_changed or self._last_state is None)
        self._last_state = c.state


def run(simulated: bool = False) -> None:
    root = tk.Tk()
    if simulated:
        transport = SimulatedTransport(account_open=True)
        companion = Companion(transport)
        CompanionApp(root, companion, live=False)
    else:
        try:
            transport = open_live_transport()
        except Exception:
            transport = SimulatedTransport(absent=True)
            companion = Companion(transport)
            companion.state = "error"
            companion.message = (
                "Live HID needs a Python hid binding or Linux hidraw. "
                "Simulated transport remains available for UI tests."
            )
            CompanionApp(root, companion, live=True)
            root.mainloop()
            return
        companion = Companion(transport)
        CompanionApp(root, companion, live=True)
    root.mainloop()
