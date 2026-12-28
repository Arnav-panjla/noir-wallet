# Noir V0 · Reliable address comparison

Follow-up to [UI_PLAN.md](UI_PLAN.md) and the [14-character row fix](../../engineering/reviews/T-UI-04A.md). This is a proposed implementation sequence. The board walkthrough is still open.

**Goal** — Connect once, load a disposable account on Noir, approve a request, compare both screens side by side and copy the matching address. If the account changes, the old address must no longer be available through Copy.

Keep the STM32F401, ATECC608A, 128×64 OLED, five buttons and USB HID. Keep sessions in RAM and words on the device. Leave creation disabled while entropy is unverified. No signing, persistent unlock, network calls, new hardware or changes to chip configuration.

## 1. Close sessions and enforce deadlines first

Work in `src/main.c`, `src/app/account.c`, `src/usb/hid_proto.c` and their headers and host tests.

- Add regressions before changing behavior. A Status report at 30,010 ms currently lets a late Center hold release an address. USB unmount clears the HID request while leaving the account open.
- Process unmount, five-minute inactivity and the 30-second request deadline before sending a queued address or accepting a button event. Recheck elapsed time at approval after any OLED refresh. Use unsigned elapsed time across tick wrap. Status traffic and a busy output endpoint must never postpone expiry.
- Route explicit exit, inactivity and mounted-to-unmounted transitions through the same account cleanup. Clear word entry, address, pending approval and any unsent address response. Redraw Home. Preserve offline use when the device has never mounted.
- Give a terminal approval, rejection or timeout priority over routine status responses. Do not discard an unsent result if TinyUSB declines the write. A new request always needs a fresh press and hold.

**Pass when** a valid hold completing at 29,999 ms can succeed, while at 30,000 ms or later it cannot. Repeat with Status traffic and a blocked endpoint. Unplug during entry, approval and queued transmission. Reconnecting must show no account and no old reply.

## 2. Keep the desktop tied to the current account

Update both protocol definitions, `../../desktop/noir_companion/{controller,transport,ui,proto}.py`, the simulator and tests together.

- First reproduce the stale Copy state by approving, matching, calling the simulator's `end_session()` and pumping the controller. Also cover opening an account after connecting while Home is displayed.
- Add a small session generation counter to Status replies. Increment on each account opening. Keep address replies exactly 20 bytes. Version the change on both ends and show an incompatible-firmware message for mismatches. Reset desktop state on every transport reconnect. The counter distinguishes account changes within a connection.
- While the window is connected, request Status once per second when idle. This revises the original no-background-query rule for local session state only. Never request an address automatically. Serialize requests so a Status check cannot replace the outstanding approval ID. Bound all waits and ignore late responses.
- On account change, closure, transport error, EOF or status silence for two seconds, hide all rows, disable Copy and forget the match. Recheck Status on Copy and write only after the same open session replies. Leave existing system clipboard contents alone. Require a fresh comparison after reconnect.
- Verify each live transport sends the 64-byte frame with the report-ID prefix required by its host API. Check Linux hidraw separately from the Python HID binding. Handle missing dependencies and unplug errors in the window without stopping the Tk event loop.

**Pass when** opening the account enables View address within two seconds without Retry. Ending and reopening between polls invalidates the previous match. A Copy click during that gap writes nothing. Missing replies, wrong IDs, unexpected response types and failed reads never enable Copy or freeze the window.

## 3. Keep both addresses visible together

Reuse the existing 14/14/14 rendering and footer helpers. Keep the current three rows visible after approval. Change just the title and footer. Left returns to Account 1. Rejection, cancellation or timeout returns to the previous screen. Preserve the five-minute idle limit.

```text
OLED                    Desktop
COMPARE ETH ADDRESS     Noir V0  •  Test account 1
0xf39fd6e51aad          0xf39fd6e51aad
88f6f4ce6ab882          88f6f4ce6ab882
7279cfffb92266          7279cfffb92266
LEFT BACK               [Mismatch] [Addresses match]
```

Use the existing public test vector. Keep the desktop rows fixed-width. Replace the seven-button strip with actions for the current step. Move keyboard focus to the next safe action, never automatically to confirmation.

| Desktop state | Visible actions |
| --- | --- |
| Disconnected or connection failed | Connect Noir or Retry |
| Waiting for account | Show “Load test words on Noir” |
| Ready | View address |
| Awaiting physical approval | Cancel and show remaining time |
| Comparing | Mismatch, Addresses match |
| Matched | Mismatch, Copy address |

Mismatch clears the desktop address and requires a new device approval. A cancelled request must ignore late approval. Display “Copied” only after the clipboard write succeeds.

**Pass when** the user can compare all 42 characters without reopening a menu. Test leading zeroes, keyboard navigation, long error messages and all OLED footers. Keep the copied address on one line.

## 4. Verify before closing the board walkthrough

Run from `v0/core` after each relevant change.

```sh
make -B && ./host_test && ./host_test_account && ./host_test_hid_proto
(cd ../../desktop && python3 -B -m unittest discover -v)
pio run
```

On a physical V0 with disposable public test words only, record the firmware revision, desktop backend, observed result and any failures for each run.

1. Connect before loading words. Confirm automatic readiness. Repeat in reverse order.
2. Reject, cancel, tap Center, hold Center before the prompt and let the prompt expire. Each attempt must leave Copy unavailable.
3. Approve with a fresh hold. Compare every row, choose Mismatch, retry, match and check the exact 42-character clipboard value.
4. End the session, wait through idle expiry in a separate run, and disconnect during a pending request. Verify both screens and Copy after each event. Test USB unmount with power retained where the existing setup permits it.
5. Power-cycle, reload the public vector and verify the same address. Check that polling never keeps the session alive.

Keep the board walkthrough open for any untested path. USB identity allocation remains unverified, so distribution stays deferred.
