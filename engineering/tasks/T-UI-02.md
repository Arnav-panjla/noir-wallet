# T-UI-02 — USB HID bridge

Mode: B
Depends on: T-UI-01 PASS
Implementer: `worker-implementer` (`grok-4.7-medium`)
Verifier: `worker-verifier` (`composer-2.5`)

## Objective

Replace the discarded HID receive path with a read-only Noir protocol: Status, Request address, Cancel. Return the 20-byte address only after on-device hold-to-approve.

## Frozen protocol

One 64-byte HID report per message. Unused bytes are zero.

| Offset | Field |
|---|---|
| 0 | version = 1 |
| 1 | command |
| 2-3 | request id, little-endian |
| 4 | status |
| 5 | payload length |
| 6-63 | payload, max 58 bytes |

Host commands:

- `0x01` Status
- `0x02` Request address
- `0x03` Cancel

Device commands:

- `0x81` Status response
- `0x82` Address response
- `0x83` Error / reject / timeout / cancel

Status values:

- `0x00` no account
- `0x01` account ready
- `0x02` pending approval
- `0x03` rejected
- `0x04` cancelled
- `0x05` timeout
- `0x06` malformed or busy
- `0x07` no pending request

Rules:

- Status returns session state only. No address, no words.
- Address response payload is exactly 20 raw bytes, and only after approval.
- One outstanding request. Concurrent or malformed reports get `0x06`.
- Pending request expires after 30 seconds.
- Session end, idle timeout, USB unmount, Left reject, or Cancel clears the pending request.
- Approval requires a fresh Center press, then the existing 500 ms long-press. Ignore an already-held Center and consume its release. A tap never approves.
- Keep servicing TinyUSB in the main loop. Queue the request; do not block in the HID callback.

## USB identity

UI_PLAN requires a distinct Noir identity and forbids matching Ledger devices.

- Stop advertising Ledger VID/PID `0x2C97:0x5011` and the strings `Ledger` / `Nano S Plus`.
- Use manufacturer `Noir` and product `Noir V0`.
- Candidate open-source IDs already present behind `NOIR_HONEST_VID`: `0x1209:0x4E4B`.
- Do not claim those IDs are allocated unless a literature note records a retrieved source.
- If allocation is unverified, still use a distinct non-Ledger identity for this local research firmware and record that distribution is blocked.

## Files permitted to change

- `v0/core/src/usb/hid_callbacks.c`
- `v0/core/src/usb/usb_descriptors.c`
- `v0/core/src/usb/usb_descriptors.h`
- new HAL-free protocol files under `v0/core/src/usb/` or `v0/core/src/app/`
- `v0/core/src/main.c`
- `v0/core/src/app/account.c`, `account.h`
- `v0/core/src/ui/screens.c`, `screens.h` if the share screen needs it
- host tests and `v0/core/Makefile`
- `v0/core/platformio.ini` only if an include path is required
- `engineering/results/T-UI-02-implementer.txt`
- `engineering/results/T-UI-02-snapshot.txt`
- `engineering/literature/T-UI-02-usb-id.md` if this worker records the ID check

## Constraints

- No signing, no seed over USB, no flash persistence.
- No desktop app in this task.
- Do not flash hardware.
- Public test address only: `f39fd6e51aad88f6f4ce6ab8827279cfffb92266`
- Keep T-UI-01 lifecycle behavior.

## Required tests

Host-test the protocol/session module for:

- Status with no account and with account ready
- Request address does not return bytes before approval
- Approval returns exactly 20 bytes of the public vector
- Reject, cancel, timeout, unplug/session change
- Malformed length/version/command
- Concurrent request rejected
- Held Center does not approve
- Late reply after cancel/timeout is ignored

Then:

- `cd v0/core && make && ./host_test && ./host_test_account` plus the new protocol test binary
- `pio run`

## Acceptance criteria

- HID callback no longer discards valid reports.
- Device does not match Ledger VID/PID or Ledger strings.
- Address bytes leave the device only after approval.
- Host protocol tests pass.
- Firmware builds.
- T-UI-01 host tests still pass.
