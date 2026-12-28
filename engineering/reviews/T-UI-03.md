# T-UI-03 verification review

**Verifier:** worker-verifier  
**Snapshot:** `engineering/results/T-UI-03-snapshot.txt` (2026-12-26T01:12:10+05:30)  
**Evidence inspected:** snapshot hashes (recomputed), full `desktop/` tree, README desktop section, executor transcript `engineering/results/T-UI-03-exec.txt`

## Snapshot match

Recomputed SHA-256 for all 10 paths in the snapshot file. **ALL MATCH (10/10).** Tree matches snapshot; verification proceeded.

## Commands run

```bash
cd /home/arnav-panjla/Desktop/Codes/ToDo/serious_todo/noir-wallet && PYTHONPATH=desktop python3 -m unittest discover -s desktop/tests -v
```

**Exit 0 — 13/13 OK** (same set as executor transcript).

Firmware host tests (`make && ./host_test*`) were **not** rerun by verifier; see unsupported claims below.

## Verdict: **PASS**

Each desktop-scope acceptance criterion below has direct code and/or test evidence.

## Acceptance criteria

| Criterion | Result | Evidence |
|-----------|--------|----------|
| `desktop/` with simulated transport + Tkinter UI | Met | `SimulatedTransport` (`transport.py`), `CompanionApp` (`ui.py`), `run(--simulate)` (`__main__.py`) |
| Tests pass without hardware | Met | Verifier: 13/13 unittest OK; no HID hardware required |
| No secret inputs | Met | No seed/mnemonic/passcode/private-key UI or controller fields; `test_controller_has_no_secret_fields`; messages direct user to device only |
| Copy gating works | Met | `copy_enabled` false until `addresses_match()`; `test_copy_gated_until_addresses_match`; clipboard only in `on_copy()` |
| Address 14/14/14, lowercase `0x` + 40 hex | Met | `address.py` `ROW_LEN=14`, `format_rows`; `test_public_vector_fourteen_split`, `test_leading_zero_address_formatting`. Public vector rows: `0xf39fd6e51aad` / `88f6f4ce6ab882` / `7279cfffb92266` (UI_PLAN prose example line-breaks omit `82` from row 2; desktop uses correct contiguous 14-char slices) |
| Copied value length 42 | Met | `COPY_LEN=42`; `test_copied_value_length_42` |
| Live HID opens only 0x1209:0x4E4B, not Ledger 0x2C97 | Met | `proto.py` constants; `find_noir_hidraw()` skips `LEDGER_VID`; `HidApiTransport` filters enumerate; `test_live_identity_constants` |
| Status never displays address | Met | `SimulatedTransport` Status has no payload; `Companion._handle_report` ignores Status payload; `test_status_never_displays_address_even_with_buggy_payload` |
| Request-id mismatch ignored | Met | `Companion._handle_report` early return; `test_response_request_id_mismatch_ignored` |
| Mismatch/reconnect clear comparison | Met | `mismatch()`, `disconnect()` call `_clear_address()`; `test_mismatch_clears_address_and_copy_permission`, `test_reconnect_requires_fresh_comparison` |

## Unsupported claims (executor only)

- **Firmware host tests still pass:** claimed in `T-UI-03-exec.txt` (three binaries ALL PASS). Verifier did not independently rerun; not in verifier rerun list for this review. Desktop PASS does not depend on this.

## Unresolved / follow-up (non-failing for T-UI-03)

- **Firmware local Show address wrap:** `v0/core/src/main.c` `render_addr()` still uses ~20/20/2 hex layout (`memcpy` 18+20), while HID share path in same file uses 12+14+14 (`render_share`-style). `UI_PLAN.md` asked for 14-character rows on device Show address; T-UI-03 explicitly did not require firmware change. Board walkthrough should align device display with 14/14/14 desktop rows.

## Summary

Snapshot-validated `desktop/` companion implements frozen HID framing, simulated and optional live transport (Noir VID/PID only), compare-then-copy workflow, and full unittest coverage without hardware. **PASS** for T-UI-03 acceptance criteria.