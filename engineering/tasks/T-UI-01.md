# T-UI-01 — OLED navigation and account lifecycle

Mode: B
Implementer: `worker-implementer` (`grok-4.7-medium`)
Verifier: `worker-verifier`

## Objective

Replace the V0 splash-to-generate flow with the UI_PLAN account lifecycle: load disposable test words on-device, show Account 1, show the Ethereum address locally, and end the session. No USB protocol work in this task.

## Context

- Spec: `v0/core/UI_PLAN.md` sections "Firmware interaction" and build-order item 1.
- Current firmware generates a fresh mnemonic on Center from splash (`v0/core/src/main.c`).
- Entropy is unverified/demo-grade (`engineering/ISSUES.md` I-005, `v0/schematics/ATECC-NOTES.md`). UI_PLAN: if entropy is unverified or fails, disable creation and keep test import available.
- Do not persist seeds. Do not use `storage_cfg_t.seed_entropy`.
- Public test vector only: mnemonic `test test test test test test test test test test test junk` -> address `f39fd6e51aad88f6f4ce6ab8827279cfffb92266`.

## Exact scope

Implement host-testable account/session logic plus the on-device UI that uses it.

## Files permitted to change

- `v0/core/src/main.c`
- `v0/core/src/ui/screens.c`
- `v0/core/src/ui/screens.h`
- new files under `v0/core/src/app/` for session/account/word-entry logic
- `v0/core/test/test_wallet.c` and/or a new `v0/core/test/test_account.c`
- `v0/core/Makefile`
- `v0/core/platformio.ini` only if a new include path is required
- `engineering/results/T-UI-01-implementer.txt`

## Read-only

- `v0/core/UI_PLAN.md`
- `v0/core/src/crypto/wallet.c`, `wallet.h`
- `v0/core/src/drivers/buttons.h`
- `v0/core/src/platform/gpio_map.h`
- `v0/core/lib/trezor-crypto/bip39.h`
- `v0/core/src/app/storage.h` (do not enable persistent seed storage)

## Constraints

- Research prototype. TEST ONLY. Lost on power off.
- Never type words on the computer. No real mnemonics in logs.
- Do not change USB VID/PID, HID callbacks, or descriptors.
- Do not flash hardware, lock ATECC, or edit vendored `lib/`.
- Do not claim serial number verifies authenticity.
- Keep 6-pixel advance, max 20 characters per body row, plain ASCII, dirty redraw.
- Keep existing button mapping.
- Smallest design that meets the criteria. No desktop app in this task.

## Implementation requirements

1. Put word-prefix matching, BIP-39 checksum validation, derivation, session clear, and "no words after account open" rules in a HAL-free module that host tests can compile.
2. Word entry: show word number, prefix, candidate. Up/Down cycles valid next letters. Right adds a letter. Left deletes or revisits previous word. Center accepts a complete word or a unique full match. Support short words that are prefixes of longer words.
3. Home menu: Load test words, New test wallet, Device info. New test wallet is disabled because entropy is unverified. Selecting it must not generate a wallet.
4. Before setup, show TEST ONLY and Lost on power off.
5. After valid import and backup review, Account 1 uses `m/44'/60'/0'/0/0` and empty passphrase. Keep only the public address after review. Clear temporary secrets.
6. Account 1: Show address, End session, Device info. Left from address returns to Account 1, never to words.
7. End session clears the account. Re-entry of the same test words restores the same address.
8. Device info may show chip serial and USB registers. USB status may still be enumeration-only in this task.
9. Five-minute idle timeout on physical input clears sensitive setup screens and ends the session. Host-test the timeout helper with a fake clock if practical.
10. Host tests must cover: public vector address, identical address after re-entry, invalid checksum rejected, no accidental generation, no route back to words from Account 1, prefix matching for a short word that prefixes a longer word.

## Required tests

- `cd v0/core && make && ./host_test` (or the new host test binary if split)
- If TinyUSB is present: `export PATH="$HOME/.platformio/penv/bin:$PATH" && cd v0/core && pio run`

## Acceptance criteria

- Host tests pass with the public vector.
- Firmware builds, or the implementer records the exact missing-dependency error.
- Center on home does not generate a mnemonic.
- Invalid checksum cannot open Account 1.
- Account 1 cannot navigate back to mnemonic words.
- New wallet creation stays disabled.
- No seed written to flash.
- No USB identity change.

## Deliverables

- Files changed
- Host test transcript path
- Build result or blocker
- Limitations, especially anything that still needs a board

## Snapshot rule for verifier

After implementation, record SHA-256 of every changed source/test file in `engineering/results/T-UI-01-snapshot.txt`.
