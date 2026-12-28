# T-UI-04A verification review

**Task id:** T-UI-04A  
**Verifier:** worker-verifier (Grok; implementer Composer)  
**Date:** 2026-12-26  
**Snapshot:** `engineering/results/T-UI-04A-snapshot.txt`  
**Spec:** `engineering/tasks/T-UI-04A.md`

## Snapshot match

Recomputed `sha256sum v0/core/src/main.c`:

`f36c44326670cdab05ead2e903795b82f06f4c5da5aa306ff687317ea106fca0`

**MATCH** with snapshot. Verification proceeded.

## Commands run (verifier)

```text
sha256sum v0/core/src/main.c
cd v0/core && make && ./host_test && ./host_test_account && ./host_test_hid_proto
cd v0/core && pio run
```

- Host tests: exit 0; each binary `ALL PASS (0 failures)`.
- `pio run`: SUCCESS; RAM 5.9% (3860 B); Flash 22.7% (59484 B).
- `main.c` hash unchanged after tests and firmware build.

## Code review

`render_addr()` (`v0/core/src/main.c` 208–224) and `render_share()` (226–242) use the same wrap:

- `l1`: `"0x"` + `hex[0..11]` (14 chars)
- `l2`: `hex[12..25]` (14 chars)
- `l3`: `hex[26..39]` (14 chars)

Public Hardhat vector rows: `0xf39fd6e51aad` / `88f6f4ce6ab882` / `7279cfffb92266`. Concatenation of the 40 hex digits is unchanged.

BACK on Show address: `render_addr()` still calls `ui_hint("BACK", "")`. Left handling remains in `account.c` `ACC_SCR_ADDRESS` (`ACC_IN_LEFT` → `ACC_SCR_ACCOUNT`). `host_test_account` still reports `Left from address returns to Account 1`.

## Diff versus previous snapshot

Previous `main.c` hash `c84262cb760356a2579787913bd31ebbfe92200bd07b0d912851d087f4d04131` (T-UI-02 snapshot) was not stored as a file. Reconstructing the prior `render_addr()` body (20/20/2 wrap: `memcpy` 18+20+2) from the current file produced that exact hash (**MATCH**). Unified diff of reconstructed previous vs current snapshot is limited to `render_addr()` buffer sizes and the three `memcpy` slices. Title, row y-positions, and BACK hint are unchanged. `render_share()` is unchanged. T-UI-02 USB/HID snapshot hashes still match.

## Verdict: **PASS**

## Acceptance criteria

| Criterion | Result | Evidence |
|-----------|--------|----------|
| `render_addr` and `render_share` use the same 14/14/14 wrap | Met | Source 208–242; identical `memcpy` 12/14/14 |
| Host tests pass | Met | Verifier rerun, three binaries ALL PASS |
| Firmware builds | Met | Verifier `pio run` SUCCESS on matching snapshot |
| No other firmware behavior change | Met | Reconstructed previous hash MATCH; diff only `render_addr()` wrap |

## Unsupported claims / limits

- Host tests do not compile `main.c`; they do not prove OLED wrap or on-board BACK.
- Firmware build proves compile/link only, not display on hardware.
- Implementer desktop-test claim was not rerun (not in this verifier command list).

## Unresolved issues

- Board walkthrough of the three Show-address rows remains outstanding.
- Shared I2C OLED/SE display-integrity is unchanged and out of this task scope.
