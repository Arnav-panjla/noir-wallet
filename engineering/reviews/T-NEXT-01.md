# T-NEXT-01 verification

**Task id:** T-NEXT-01  
**Spec:** `engineering/tasks/T-NEXT-01.md` / `v0/core/UI_NEXT.md` §1  
**Snapshot id:** `engineering/results/T-NEXT-01-snapshot.txt` (5 files)  
**Verifier:** worker-verifier (independent rerun)

## Snapshot match

Recomputed SHA-256 at repo root on 2026-12-26:

| File | Match |
| --- | --- |
| `v0/core/src/main.c` | yes (`922debd…`) |
| `v0/core/src/usb/hid_proto.c` | yes (`29b6492…`) |
| `v0/core/src/usb/hid_proto.h` | yes (`77b2f4b…`) |
| `v0/core/test/test_account.c` | yes (`5b7c88f…`) |
| `v0/core/test/test_hid_proto.c` | yes (`9df43b6…`) |

**5/5 MATCH.** `account.c` / `account.h` / `Makefile` not in snapshot; not re-hashed.

## Commands run

```text
cd v0/core && make -B && ./host_test && ./host_test_account && ./host_test_hid_proto
  → exit 0, ALL PASS (0 failures) each

export PATH="$HOME/.platformio/penv/bin:$PATH" && cd v0/core && pio run
  → exit 0, SUCCESS (RAM 5.9%, Flash 22.7%)
```

Executor transcript (`T-NEXT-01-exec.txt`) aligns with this rerun. No flash.

## Code review (snapshot files)

- **`hid_proto_tick`:** `expire_if_needed()` runs before the `reply_ready` early return (`hid_proto.c` 203–210). Status queue drain cannot postpone the 30 s deadline; blocked unsent Status is covered by host test “blocked endpoint timeout replaces status”.
- **`HID_EV_CENTER_LONG`:** `hid_proto_on_event` calls `expire_if_needed` and `request_expired(now_ms)` (`>= HID_PROTO_TIMEOUT_MS`) before queuing address (`hid_proto.c` 226–257). `main.c` rechecks via `hid_proto_tick` + `HAL_GetTick()` after long-press (375–379).
- **Shared cleanup:** `close_session()` wipes account, then `hid_proto_usb_unmount()` (host gone) or `hid_proto_session_end()` (376–392). Unmount/idle/explicit exit all route through it.
- **Declined HID write:** `try_send_reply()` peeks via `hid_proto_peek_reply`, calls `hid_proto_take_reply` only after `tud_hid_report` succeeds (`main.c` 296–304). Not exercised on host; logic present on snapshot.
- **Protocol:** `HID_PROTO_VERSION` 1, `HID_PROTO_TIMEOUT_MS` 30000 (`hid_proto.h`).

## Acceptance criteria

| Criterion | Evidence |
| --- | --- |
| Hold 29,999 ms succeeds; ≥30,000 ms fails | Host: `test_hid_proto.c` blocks at 293–320; expiry uses `>= 30000` |
| Status / blocked unsent reply do not postpone expiry | Host: 322–353; tick orders expiry before `reply_ready` gate |
| Unmount, idle, explicit exit share cleanup; no stale reply | `main.c` `close_session`; host unplug/reconnect 355–389+, `test_account` idle/unplug |
| Never-mounted offline preserved | Host: `test_account` “offline account…” / explicit exit |
| Unsent result retained if TinyUSB declines write | Snapshot `main.c` peek/take only on success (no host test) |
| Terminal result beats routine Status | `expire_if_needed` overwrites via `queue_reply`; blocked-endpoint test |
| Protocol version 1 | `hid_proto.h`; tests assert version byte |
| Existing host tests pass | Verifier + exec transcript |
| Firmware builds | `pio run` SUCCESS on matching tree |
| Desktop unchanged for this task | Desktop not in permitted files; no desktop paths in snapshot |

## Unsupported claims

- Implementer “pre-fix 6 failures” — not independently replayed (post-fix tree only).
- Board walkthrough / real `tud_hid_report` decline — explicitly out of scope; host tests are not board verification.

## Unresolved / limitations

- Physical USB unmount-with-power, OLED refresh timing, and TinyUSB busy IN are firmware-only.
- `desktop/` remains untracked in repo; criterion satisfied as “no edits for T-NEXT-01,” not “desktop absent from repo.”

## Verdict

**PASS** — Each acceptance criterion has host-test, build, or on-snapshot code evidence. No snapshot mismatch; prior defects (early `reply_ready` return, unmount without account wipe) are fixed in reviewed code.