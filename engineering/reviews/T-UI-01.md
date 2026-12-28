# T-UI-01 independent verification

**Task:** T-UI-01  
**Spec:** `engineering/tasks/T-UI-01.md`  
**Snapshot:** `engineering/results/T-UI-01-snapshot.txt` (9 files)  
**Review model:** Composer (cross-model; implementer Grok `grok-4.7-medium`)  
**Date:** 2026-12-26

## Snapshot match

Recomputed SHA-256 for all 9 snapshot paths on tree under review. All hashes match baseline byte-for-byte.

## Commands run (verifier)

```text
sha256sum <9 snapshot paths>          # MATCH
cd v0/core && make && ./host_test && ./host_test_account   # exit 0, ALL PASS each
git diff HEAD -- usb_descriptors.c hid_callbacks.c           # USB_UNCHANGED
```

Firmware build (`pio run`) not re-run by verifier; see executor evidence below.

## Verdict: **PASS**

## Acceptance criteria

| Criterion | Evidence |
|-----------|----------|
| Host tests pass (public vector) | Verifier rerun: `host_test` + `host_test_account`, 0 failures. Address `f39fd6e5…92266` via `TEST_MNEMONIC` in `test_account.c`. |
| Firmware builds | Executor/implementer: `pio run` SUCCESS (`engineering/results/T-UI-01-exec.txt`, `T-UI-01-implementer.txt`). Snapshot matches implementer tree. |
| Center on home does not generate mnemonic | `account.c` `handle_home`: cursor 0 → `ACC_SCR_WARN` only. Tests: `home Center starts load warning`, `home Center does not generate a wallet`. `main.c` header documents policy. |
| Invalid checksum cannot open Account 1 | `mnemonic_check` in `accept_current_word` / `derive_from_mnemonic`; `account_import_mnemonic` rejects bad phrase. UI + import tests. |
| Account 1 cannot navigate back to words | `account_words_accessible` false when `account_open`; `handle_account_menu` Left is no-op; address Left → `ACC_SCR_ACCOUNT` only. Nav tests. |
| New wallet creation disabled | `account_new_wallet_allowed()` → 0; home item 1 → `ACC_SCR_NEW_DISABLED`, no generation. |
| No seed written to flash | No `storage_*` in `main.c` or `app/account.c`. `storage.h` unchanged contract; flash write only in `storage.c` (not linked into new session path per scope). |
| No USB identity change | `usb_descriptors.c` / `hid_callbacks.c` identical to `HEAD`; VID/PID 0x2C97/0x5011 unchanged. |

## UI_PLAN build-order item 1 (code review)

- **TEST ONLY / Lost on power off:** `main.c` home title and warning screen (`ui_title("TEST ONLY")`, `Lost on power off`).
- **Word prefix entry / short prefixes:** `word_entry.c` + host tests (`act` vs `across`).
- **Device info:** home menu item 3 → `ACC_SCR_INFO`; `main.c` shows serial/USB regs.
- **20-char row bound:** `screens.c` `line[21]`, loop `p < 20`; `screens.h` comment.
- **Secrets cleared after derivation:** `open_from_words` → `wipe_words`; `derive_from_mnemonic` memzeros seed/keys/mnemonic buffers.

## Unsupported / residual risk

- **Board/OLED:** Host tests do not prove on-device rendering, button debounce, or I2C display behavior.
- **RAM hygiene:** Tests use `account_words_accessible` and empty `words[]` after wipe, not a full-memory scan for mnemonic fragments.
- **Idle timeout:** Helper tested with fake clock; physical 5-minute idle not exercised on hardware.

## Unresolved issues

None blocking acceptance for Mode B host-verifiable scope.