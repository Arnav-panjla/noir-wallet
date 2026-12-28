# T-NEXT-01 — Close sessions and enforce deadlines

Mode: B
Spec: `v0/core/UI_NEXT.md` section 1
Implementer: `worker-implementer` (`grok-4.7-medium`)
Verifier: `worker-verifier` (`composer-2.5`)

## Objective

Make session close and request expiry happen before any queued address send or button approval. USB unmount, explicit exit, and five-minute inactivity must share one account cleanup path.

## Observed current defects

- `hid_proto_tick()` returns while `reply_ready` is set, so a blocked HID endpoint can postpone the 30-second deadline.
- `hid_proto_on_event(HID_EV_CENTER_LONG)` does not recheck elapsed time, so a late hold can still release an address.
- `main.c` unmount calls `hid_proto_usb_unmount()` and leaves the account open.
- Status currently has payload length 0. Do not add the session generation counter in this task.

## Frozen behavior

- Keep protocol version 1 for this task.
- Use unsigned elapsed time: `(uint32_t)(now - since)`.
- A valid hold completing at 29,999 ms may succeed. At 30,000 ms or later it must not.
- Process unmount, idle expiry, and request expiry before sending a queued address or accepting a button event.
- Recheck elapsed time at approval, including after any OLED refresh.
- Status traffic and a busy output endpoint must never postpone expiry.
- Explicit exit, inactivity, and mounted-to-unmounted transitions use the same account cleanup: clear word entry, address, pending approval, and any unsent address response; redraw Home.
- Preserve offline use when the device has never mounted.
- Terminal approval, rejection, or timeout has priority over routine Status responses.
- Do not discard an unsent result if TinyUSB declines the write.
- A new request always needs a fresh press and hold.
- Keep T-UI-01 lifecycle, creation disabled, RAM-only session, 14/14/14 address rows.

## Files permitted to change

- `v0/core/src/main.c`
- `v0/core/src/app/account.c`, `account.h`
- `v0/core/src/usb/hid_proto.c`, `hid_proto.h`
- `v0/core/test/test_account.c`
- `v0/core/test/test_hid_proto.c`
- `v0/core/Makefile` only if needed
- `engineering/results/T-NEXT-01-implementer.txt`
- `engineering/results/T-NEXT-01-snapshot.txt`

## Constraints

- Add the regression tests first and record the pre-fix failure if practical.
- No desktop changes in this task.
- No signing, flash persistence, ATECC lock, or USB VID/PID change.
- Do not flash hardware.
- Public test vector only.

## Required tests

Host tests must cover:

- hold at 29,999 ms succeeds
- hold at 30,000 ms fails
- Status traffic during a pending request does not postpone expiry
- blocked/unsent reply does not postpone expiry
- unplug during entry, approval, and queued transmission
- reconnect/session after unmount shows no account and no old reply
- never-mounted offline account use still works
- idle timeout still ends the session

Then run:

```sh
cd v0/core && make -B && ./host_test && ./host_test_account && ./host_test_hid_proto
export PATH="$HOME/.platformio/penv/bin:$PATH" && cd v0/core && pio run
```

## Acceptance criteria

- The pass conditions in UI_NEXT section 1 are host-tested.
- Existing host tests still pass.
- Firmware builds.
- Protocol version remains 1.
- Desktop files unchanged.
