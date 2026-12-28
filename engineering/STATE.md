# State

Updated: 2026-12-26 after authorized DFU upload of T-NEXT-04 snapshot firmware. DFU write succeeded. Application USB enumeration not yet observed. Board walkthrough is still open. If this file disagrees with a chat, this file wins until a result file updates it.

Noir Wallet is an open hardware-wallet research prototype. It is not a production wallet.

## Current status

| Area | State | Evidence |
|---|---|---|
| V0 firmware | UI_NEXT §1–3 accepted for host/firmware/desktop scope. Current image written over DFU (`firmware.bin` sha256 `5dab5f9a…a759`). OLED not observed. USB application enumeration not observed after DFU leave. | `engineering/results/T-NEXT-05-build.txt`, `engineering/results/T-NEXT-05-flash.txt` |
| V0 USB | Protocol version 2. Local research identity `0x1209:0x4E4B`. Allocation unverified. Distribution blocked. After this flash, `1209:4e4b` was not present on `lsusb`. | `engineering/results/T-NEXT-05-flash.txt` |
| V0 desktop | UI_NEXT §2–3 accepted for simulated-transport scope. Live HID not board-verified. hidraw nodes are currently root-only; PlatformIO udev rules file is empty. | `engineering/reviews/T-NEXT-03.md` |
| V0 keys | Ethereum keys derived on the MCU. ATECC608A is not the secp256k1 signing store. Session is RAM-only. | `v0/core/src/app/account.c` |
| V0 entropy | Demo-grade. Creation stays disabled. Config lock is not authorized. | `v0/schematics/ATECC-NOTES.md` |
| V0 host tests | T-NEXT-04 software gate PASS. T-NEXT-05 rebuild SUCCESS, flash 59812 B. Snapshot `engineering/results/T-NEXT-04-snapshot.txt`. | `engineering/reviews/T-NEXT-04.md`, `engineering/results/T-NEXT-05-build.txt` |
| V1 schematic | KiCad 10 schematic present. README records ERC 0 errors / 0 warnings. | `v1/PCB/wallet_v1/ERC.rpt` |
| V1 PCB | Board outline exists. No footprints placed. Layout not done. | `v1/PCB/wallet_v1/wallet_v1.kicad_pcb` |
| V1 firmware | Not started. | `README.md` |
| V1 enclosure | Fusion CAD reported done in README. | `README.md` |

## Architecture conflict

README V1 hardware is STM32F411CEU6 + SE050C2. The V1 secure-element report recommends SE051C2 + STM32U5-class MCU, with TA101 as fallback. That conflict is unresolved. See `engineering/ISSUES.md`.

## Active assignments

- T-NEXT-05: board reset / enumeration check, then UI_NEXT §4 walkthrough. Spec `engineering/tasks/T-NEXT-05.md`.

## Next recommended action

Press NRST without BOOT0, confirm OLED and USB enumeration, then run the UI_NEXT §4 walkthrough with public test words only. Do not lock ATECC. Do not start signing, persistent PIN unlock, or real-fund work.

## Read first in a new session

1. This file
2. `engineering/ROADMAP.md`
3. `engineering/ARCHITECTURE.md`
4. `engineering/ISSUES.md`
5. `engineering/MODEL_ROUTING.md`
