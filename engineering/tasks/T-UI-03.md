# T-UI-03 — Desktop companion

Mode: B
Depends on: T-UI-02 PASS
Implementer: `worker-implementer` (`grok-4.7-medium`)
Verifier: `worker-verifier` (`composer-2.5`)

## Objective

Add a local Linux desktop companion that talks the frozen Noir HID protocol, keeps the address hidden until device approval, and copies only after the user confirms the three displayed rows match.

## Frozen protocol

Use `engineering/tasks/T-UI-02.md`. Device identity for live HID: VID `0x1209`, PID `0x4E4B`. Do not open Ledger `0x2C97` devices.

## UI contract

Single Tkinter pane, Linux first, offline.

States and actions are exactly those in `v0/core/UI_PLAN.md` Desktop companion table.

Address display:

- lowercase hex with `0x`
- three rows of 14 characters, because `0x` plus 40 hex digits is 42 characters
- example for public vector `f39fd6e51aad88f6f4ce6ab8827279cfffb92266`:

```text
0xf39fd6e51aad
88f6f4ce6ab8
8279cfffb92266
```

Desktop must follow this UI_PLAN 14/14/14 split. Do not change firmware in this task. If firmware still uses a different wrap, record that as a board-walkthrough follow-up.

Copy:

- disabled until Addresses match
- copied value is exactly 42 characters: `0x` plus 40 lowercase hex digits
- no automatic clipboard write

## Files permitted to change

- new `desktop/` tree
- `engineering/results/T-UI-03-implementer.txt`
- `engineering/results/T-UI-03-snapshot.txt`
- root `README.md` only to add a short desktop run note

## Constraints

- No seed, passcode, or private-key inputs
- No saved account history
- No background queries
- Simulated transport required for UI tests
- Live HID is optional if no device is attached; tests must not require hardware
- Do not edit firmware unless a compile-breaking desktop dependency forces a README-only note
- Do not flash hardware
- Do not log mnemonic words

## Required tests

Python tests covering:

- leading-zero address formatting
- wrong response length rejected
- response request-id mismatch ignored
- copy gated until Addresses match
- Mismatch clears address and copy permission
- reconnect requires a fresh comparison
- copied value length 42
- simulated transport can complete Status -> Request address -> approved 20-byte response

## Acceptance criteria

- `desktop/` exists with simulated transport and Tkinter UI
- tests pass without hardware
- no secret inputs
- copy gating works
- address formatting matches UI_PLAN
- firmware host tests still pass if rerun
