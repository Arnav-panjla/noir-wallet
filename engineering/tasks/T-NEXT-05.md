# T-NEXT-05 — Upload current V0 firmware and start board walkthrough

Mode: A / hardware bring-up
Spec: `v0/core/UI_NEXT.md` section 4
Depends on: T-NEXT-04 software gate PASS
User approval: 2026-12-26, “lets test it and upload it”, then DFU confirmed.

## Objective

Upload the current research firmware to the attached BlackPill over STM32 ROM DFU, confirm USB enumeration, then collect board-walkthrough evidence. Public test words only.

## Constraints

- Flash is authorized for this local research board only.
- Do not lock ATECC.
- Do not change USB VID/PID.
- Do not start signing, persistent unlock, or real-fund work.
- Public test vector only: `test test test test test test test test test test test junk`.
- Do not invent hardware observations.

## Upload

Board must be in DFU (`0483:df11`). After upload, the device should leave DFU and enumerate as `1209:4e4b`.

## Board walkthrough

Record firmware snapshot, desktop backend, observed result, and failures for UI_NEXT §4 items 1–5. Keep any untested path open.
