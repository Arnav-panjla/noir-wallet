# T-NEXT-04 verification

**Task id:** T-NEXT-04  
**Snapshot:** `engineering/results/T-NEXT-04-snapshot.txt` (13 files)  
**Verifier:** worker-verifier  
**Date:** 2026-12-26

## Revision identity

- **Snapshot hashes** are the revision under review (not `git HEAD`).
- **`git rev-parse HEAD`:** `668cee00d0aa7d101cf8632bbe2f7bd5338f9700` — UI_NEXT firmware/desktop work is largely **uncommitted/untracked**; working tree is dirty (modified and `??` paths per `git status`). Snapshot-listed sources match the recorded digests.

## Snapshot match

Recomputed `sha256sum` for all 13 snapshot paths at repo root: **13/13 OK** before and after verifier commands (`sha256sum -c engineering/results/T-NEXT-04-snapshot.txt`, exit 0).

## Commands run (verifier)

| Command | Result |
|---------|--------|
| `cd v0/core && make -B && ./host_test && ./host_test_account && ./host_test_hid_proto` | exit 0; ALL PASS (0 failures each) |
| `cd desktop && python3 -B -m unittest discover -v` | exit 0; Ran 40 tests, OK |
| `export PATH="$HOME/.platformio/penv/bin:$PATH" && cd v0/core && pio run` | SUCCESS; Flash 59812 B, RAM 3872 B |
| `git rev-parse HEAD` | `668cee00d0aa7d101cf8632bbe2f7bd5338f9700` |
| `lsusb` (list only; no HID open, no flash) | exit 0; **no** `1209:4e4b` device present |
| `HID_PROTO_VERSION` in `hid_proto.h` | **2** |
| VID/PID in `usb_descriptors.c` | `0x1209` / `0x4E4B` (comments: allocation UNVERIFIED, local research) |

Executor transcript (`engineering/results/T-NEXT-04-exec.txt`) matches verifier outcomes on all mechanical checks.

## Acceptance criteria

| Criterion | Evidence |
|-----------|----------|
| Snapshot hashes match | 13/13 OK before/after (verifier) |
| Host tests ALL PASS | `host_test`, `host_test_account`, `host_test_hid_proto` |
| Desktop unittest OK | 40 tests, OK |
| `pio run` SUCCESS | blackpill_f401cc build SUCCESS |
| Protocol version remains 2 | `hid_proto.h:10` |
| Local research USB identity `0x1209:0x4E4B` | `usb_descriptors.c:21–22` |
| Board walkthrough items 1–5 untested in this assignment | Exec closing note + verifier: **no** physical V0 session, flash, or HID open performed |
| USB identity allocation unverified; distribution deferred | Source comments + task/UI_NEXT §4; no allocation claim in evidence |

## Verdict

**PASS** (UI_NEXT §4 **software gate** only)

## Unsupported claims

None in executor acceptance summary; software results independently reproduced.

## Unresolved issues

- **Board walkthrough 1–5** remain open (connect order, reject/cancel/expiry on device, full compare/copy on OLED, session/unmount/idle, power-cycle). Not run in T-NEXT-04; expected for this task.
- Host tests do **not** link `main.c`; they do **not** prove OLED, buttons, or live USB behavior.
- `lsusb` on verifier host shows no Noir research device; does not invalidate source VID/PID.
- Public USB PID allocation still **unverified**; distribution remains deferred.