# T-UI-02 verification review

**Task id:** T-UI-02  
**Verifier:** worker-verifier (composer-2.5)  
**Date:** 2026-12-26  

## Snapshot match

Recomputed SHA-256 for all eight files in `engineering/results/T-UI-02-snapshot.txt`. All **MATCH** (same hashes as recorded).

## Commands run (verifier)

```text
sha256sum <snapshot files>
cd v0/core && make && ./host_test && ./host_test_account && ./host_test_hid_proto
```

Exit code 0; all three host binaries reported `ALL PASS (0 failures)`.

**Firmware build:** Not rerun. Executor `pio run` on matching snapshot (`engineering/results/T-UI-02-exec.txt`, SUCCESS) accepted per assignment.

## Code review (snapshot files)

| Area | Finding |
|------|---------|
| `hid_callbacks.c` | OUTPUT reports call `hid_proto_enqueue` only; no discard of valid-length reports at callback. |
| `hid_proto.c` / `.h` | 64-byte report, version/cmd/status/len layout; Status/Request/Cancel; address reply 20 bytes only on `HID_EV_CENTER_LONG` when `armed` and not `ignore_held`; 30s timeout; concurrent/malformed → `0x06`; session end / unmount / Left / Cancel clear pending. |
| `usb_descriptors.c` | Advertises `0x1209:0x4E4B`, strings `Noir` / `Noir V0`. No `0x2C97` / `0x5011` in descriptor data. Word `Ledger` appears only in file header comment (“Do not advertise…”). |
| `main.c` | Main loop: `tud_task`, `hid_proto_tick`, drain replies via `tud_hid_report`, wire buttons to `hid_proto_on_event` while pending, `hid_proto_session_end` on idle timeout / manual session close, `hid_proto_usb_unmount` on disconnect. |
| `test_hid_proto.c` | Exercises status (no address), no reply before approval, approval vector, tap, held Center, reject, cancel, timeout, late approval, unmount, session end, malformed, concurrent, no-account. |

Repo-wide `src/` grep: only `usb_descriptors.c` sets USB VID/PID; no Ledger IDs in compiled identity.

## Frozen protocol checklist

| Rule | Evidence |
|------|----------|
| 64-byte reports | `HID_PROTO_REPORT_LEN`; reject `q_len != 64` |
| Status without account data | `session_status()` + `plen == 0`; tests check bytes 6+ |
| 20-byte address only after approval | `queue_reply(ADDR_RSP, …, 20)` only in long-press handler |
| One outstanding request | Second request → busy; test concurrent |
| 30s timeout | `HID_PROTO_TIMEOUT_MS`; test |
| Cancel on session change | Cancel cmd, `session_end`, unmount, Left reject |
| Fresh Center then long-press | `ignore_held` / `armed`; held-center test |
| Tap never approves | release clears `armed`; tap test |

## Verdict: **PASS**

### Acceptance criteria

| Criterion | Met? | Evidence |
|-----------|------|----------|
| HID callback does not discard valid reports | Yes | `hid_callbacks.c` enqueues; protocol handles 64-byte reports |
| No Ledger VID/PID or advertised Ledger strings | Yes | Descriptors + string table; Ledger only in comment |
| Address leaves device only after approval | Yes | `hid_proto.c` + host tests |
| Host protocol tests pass | Yes | Verifier rerun `host_test_hid_proto` |
| Firmware builds | Yes | Executor `pio run` on matching snapshot |
| T-UI-01 host tests still pass | Yes | Verifier rerun `host_test`, `host_test_account` |

### Unsupported claims

None material. Executor host/pio transcripts align with verifier host rerun.

### Unresolved / out of scope

- Host tests do not prove on-board USB timing or TinyUSB callback behavior on hardware.
- `v0/core/src/platform/tusb_config.h` (outside snapshot) still mentions “Ledger Nano S Plus” in comments; not part of USB string/device descriptor advertisement.
- `0x1209:0x4E4B` allocation **UNVERIFIED** (`engineering/literature/T-UI-02-usb-id.md`); acceptable for local research per task/UI_PLAN.
- While `reply_ready`, a second inbound report sets `q_overflow` and may surface as malformed rather than busy; low risk for single-request protocol, not exercised by tests.