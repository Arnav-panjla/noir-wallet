# T-NEXT-03 verification

**Task id:** T-NEXT-03  
**Snapshot:** `engineering/results/T-NEXT-03-snapshot.txt` (4 files)  
**Verifier:** worker-verifier  
**Date:** 2026-12-26

## Snapshot match

Recomputed with `sha256sum -c engineering/results/T-NEXT-03-snapshot.txt` at repo root: **4/4 OK** (exit 0). Tree matches snapshot.

## Commands run

| Command | Result |
|---------|--------|
| `cd v0/core && make -B && ./host_test && ./host_test_account && ./host_test_hid_proto` | exit 0, ALL PASS (each) |
| `cd desktop && python3 -B -m unittest discover -v` | exit 0, Ran 40 tests, OK |
| `pio run` (v0/core) | SUCCESS, Flash 59812 B |

Executor transcript (`engineering/results/T-NEXT-03-exec.txt`) aligns with verifier reruns.

## Code review (OLED — host tests do not compile `main.c`)

- `render_compare()` reuses `fill_addr_rows()` (14+14+14 via `0x`+12 / 14 / 14), title `COMPARE ETH ADDRESS`, footer `LEFT BACK` (`main.c` ~246–257).
- After approval: `finish_pending_ui()` sets `compare_visible = 1` only when `last_reply_was_address()` (~323–328).
- Left on compare: clears `compare_visible`, `session.screen = ACC_SCR_ACCOUNT` (~427–431).
- Reject/cancel/timeout: pending ends without ADDR_RSP → `compare_visible` unchanged (0) → `render()` returns to prior account screen (~289–308, ~323–329).
- `HID_PROTO_VERSION` remains **2** (`hid_proto.h:10`).

## Acceptance criteria

| Criterion | Evidence |
|-----------|----------|
| OLED compare: three 14-char rows, title/footer frozen | Code: `render_compare` + `fill_addr_rows` |
| Left → Account 1 | Code: `ACC_SCR_ACCOUNT` on BTN_LEFT |
| Reject/cancel/timeout → previous screen | Code: `finish_pending_ui` gating; `host_test_hid_proto` reject/cancel/timeout paths PASS |
| Desktop step-only actions | `visible_actions()` table in `ui.py`; `test_state_specific_actions` |
| Focus never auto on Addresses match | `safe_focus_action` skips `match`; `test_focus_never_lands_on_addresses_match` |
| Mismatch clears address, needs new approval | `controller.mismatch()`; `test_mismatch_*` |
| Cancel ignores late approval | `_cancel_from_id` in `controller.py`; `test_cancel_ignores_late_approval` |
| Copied only after clipboard success | `ui.py` verify-after-append; `test_copied_not_shown_when_clipboard_write_fails` |
| Leading zero / keyboard / long error tests | `test_leading_zero_*`, `test_keyboard_navigation_*`, `test_long_error_message_*` — all ok |
| Protocol version 2 | `hid_proto.h`, `test_protocol_version_is_two`, host status version tests |
| T-NEXT-01/02 preserved | Generation/timeout/unplug/cancel-late host tests; desktop poll/copy/session tests (40/40) |
| Firmware build | `pio run` SUCCESS (verifier + exec) on matching snapshot |

## Verdict

**PASS**

## Unsupported claims

None in executor summary; all mechanical claims reproduced.

## Unresolved issues

- OLED compare/back navigation and row layout are **not** exercised on hardware or in host tests (`main.c` not in host_test link).
- Board walkthrough per UI_NEXT §4 remains open (out of T-NEXT-03 scope).