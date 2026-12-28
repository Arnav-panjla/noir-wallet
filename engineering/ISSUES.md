# Issues

## I-001 — V1 part conflict

README/schematic: STM32F411CEU6 + SE050C2.
`v1/publication/secure-element-report.tex`: SE051C2 + STM32U5, TA101 fallback.
Status: open. Needs a user decision before V1 PCB placement or V1 firmware.

## I-002 — V0 HID receive path discards frames

Replaced by T-UI-02. Callback now queues reports. Host-tested, not hardware-verified.
Status: closed for firmware scope.

## I-003 — V0 is not a signing wallet

No production transaction review or signing flow. `wallet_sign` exists as a crypto helper; the product path does not.
Status: open. Deferred by `v0/core/UI_PLAN.md`.

## I-004 — Entropy and chip identity comments disagree

Hardware notes identify ATECC608A, revision `00006002`. Several firmware comments still say ATECC608B and "certified-random".
Status: open documentation/firmware honesty issue.

## I-005 — Demo entropy and flash seed storage

ATECC config lock is pending. Current RNG path is demo-grade. `storage_cfg_t` includes `seed_entropy`.
Status: open. Do not enable persistent real-wallet storage on this design.

## I-006 — Shared I2C display bus

V0 and current V1 notes put OLED and secure element on one I2C bus.
Status: open residual threat. Document, do not paper over.

## I-007 — V1 PCB has outline only

`wallet_v1.kicad_pcb` has Edge.Cuts and no footprints.
Status: open. U4 still needs a custom HX2QFN20 footprint per README.

## I-008 — USB identity

Local research firmware advertises `0x1209:0x4E4B`, `Noir` / `Noir V0`.
Literature: `engineering/literature/T-UI-02-usb-id.md`. Allocation remains unverified.
Status: open for distribution. Local research identity is in tree.

## I-009 — Verifier model pin unavailable

Superseded by D-003. User instructed all worker tasks to use Grok or Composer.
Status: closed. T-UI-01 still needs a Composer verification pass.
