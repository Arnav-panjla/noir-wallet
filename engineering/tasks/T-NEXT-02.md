# T-NEXT-02 — Keep the desktop tied to the current account

Mode: B
Spec: `v0/core/UI_NEXT.md` section 2
Depends on: T-NEXT-01 PASS
Implementer: `worker-implementer` (`grok-4.7-medium`)
Verifier: `worker-verifier` (`composer-2.5`)

## Objective

Detect account changes while the desktop stays connected, invalidate stale Copy state, and poll local session Status without ever requesting an address automatically.

## Frozen protocol v2

- `HID_PROTO_VERSION` and desktop `VERSION` become 2.
- Host Status / Request address / Cancel still carry payload length 0.
- Status response payload is exactly 1 byte: the account generation counter.
- Generation starts at 0 and increments on each account opening, including reopen after close. Wrap uint8.
- Address response payload remains exactly 20 bytes.
- Version mismatch shows incompatible firmware and never enables Copy.
- Do not put the address in Status.

## Desktop rules

- First add failing tests for: approve, match, simulator `end_session()`, pump controller, Copy must be disabled. Also opening an account after connect while Home/no-account is displayed.
- While connected and idle, request Status once per second. This revises the earlier no-background-query rule for local session state only.
- Never request an address automatically.
- Serialize requests so a Status poll cannot replace an outstanding approval request id.
- Bound all waits. Ignore late responses.
- On account generation change, closure, transport error, EOF, or status silence for two seconds: hide rows, disable Copy, forget the match.
- Recheck Status on Copy. Write clipboard only after the same open generation replies.
- Leave existing system clipboard contents alone.
- Require a fresh comparison after reconnect. Reset desktop state on every transport reconnect.
- Verify live transports send the 64-byte frame with the report-ID prefix required by the host API. Check Linux hidraw separately from any Python HID binding.
- Missing dependencies and unplug errors must not stop the Tk event loop.

## Files permitted to change

- `v0/core/src/usb/hid_proto.c`, `hid_proto.h`
- `v0/core/src/main.c` only if generation must be published from account open/close
- `v0/core/src/app/account.c`, `account.h` only if needed for generation
- `v0/core/test/test_hid_proto.c`
- `desktop/noir_companion/*.py`
- `desktop/tests/*.py`
- `README.md` only if the desktop run note must mention protocol v2
- `engineering/results/T-NEXT-02-implementer.txt`
- `engineering/results/T-NEXT-02-snapshot.txt`

## Constraints

- Keep T-NEXT-01 deadline and unmount cleanup behavior.
- No signing, flash persistence, or USB VID/PID change.
- Do not flash hardware.
- Public test vector only.
- Section 3 visual compare layout is out of scope except where Copy invalidation requires a state change.

## Required tests

Desktop tests without hardware:

- stale Copy after `end_session()` is reproduced and then fixed
- opening an account after connect enables View address within two seconds of simulated polls
- ending and reopening between polls invalidates the previous match
- Copy click during that gap writes nothing
- missing replies, wrong IDs, unexpected response types, failed reads never enable Copy
- version mismatch is incompatible firmware
- reconnect requires a fresh comparison

Firmware:

- Status response includes generation
- generation increments on account open
- version 1 reports are rejected after the bump

Then run:

```sh
cd v0/core && make -B && ./host_test && ./host_test_account && ./host_test_hid_proto
cd desktop && python3 -B -m unittest discover -v
export PATH="$HOME/.platformio/penv/bin:$PATH" && cd v0/core && pio run
```

## Acceptance criteria

- UI_NEXT section 2 pass conditions are host/desktop tested.
- Protocol version is 2 on both ends.
- Address replies remain 20 bytes.
- T-NEXT-01 host tests still pass after version/payload updates.
- Firmware builds.
