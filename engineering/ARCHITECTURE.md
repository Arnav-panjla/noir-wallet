# Architecture

## V0 trust split

- MCU: STM32F401CCU6. Owns UI, USB HID, BIP-39/BIP-32, and secp256k1 signing material today.
- Secure element: ATECC608A on the shared I2C1 bus with the SSD1306 OLED. Used for serial and random-command paths. Not the Ethereum signing-key store.
- Display and buttons: 128x64 OLED, five active-low buttons. Pin map source of truth: `v0/core/src/platform/gpio_map.h`.
- Host link: TinyUSB HID, 64-byte reports. Receive callback currently discards frames.

Shared I2C means OLED traffic is visible on the same bus as ATECC traffic.

## V1 intended direction

README schematic target: 75 x 30 mm 4-layer board, STM32F411CEU6, SE050C2, USB-C, OLED header, five buttons, SWD.

Research report target: SE051C2 with Platform SCP03 and an STM32U5-class MCU. SE choice does not by itself solve a compromised MCU or a substituted OLED.

Until `engineering/DECISIONS.md` records a part freeze, workers must not silently rewrite the schematic to match the report, or the report to match the schematic.

## Invariants

- On-device confirmation must bind to the exact action the device will take.
- Desktop software must not receive seed words, passcodes, or private keys.
- Public test vectors only in automated tests.
- Distinct USB identity from Ledger devices before any distribution.
- Vendored TinyUSB and trezor-crypto stay upstream unless a task explicitly patches them.
