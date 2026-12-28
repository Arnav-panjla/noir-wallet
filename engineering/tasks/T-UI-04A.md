# T-UI-04A — Match device Show address wrap to UI_PLAN

Mode: A
Depends on: T-UI-03 PASS
Worker: `worker-executor` (`composer-2.5`)
Verifier: `worker-verifier` (`grok-4.7-medium`) because Composer implemented this change

## Objective

Make the on-device Show address screen use the same three 14-character rows as the share screen and desktop companion.

## Exact scope

Change only `render_addr()` in `v0/core/src/main.c` so the public address is shown as:

```text
0x + first 12 hex digits
next 14 hex digits
final 14 hex digits
```

Reuse the same wrap already used by `render_share()`. Keep BACK behavior.

## Files permitted to change

- `v0/core/src/main.c`
- `engineering/results/T-UI-04A-implementer.txt`
- `engineering/results/T-UI-04A-snapshot.txt`

## Required tests

- `cd v0/core && make && ./host_test && ./host_test_account && ./host_test_hid_proto`
- `pio run`
- desktop tests remain unchanged and should still pass

## Acceptance criteria

- `render_addr()` and `render_share()` use the same 14/14/14 wrap
- host tests pass
- firmware builds
- no other firmware behavior change
