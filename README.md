<div align="center">

# Noir Wallet

**Open hardware-wallet research from Blockchain Society, IIT Delhi**

[![Website](https://img.shields.io/badge/Website-noirwallet.blocsoc.in-black?style=flat-square)](https://noirwallet.blocsoc.in)
[![Paper](https://img.shields.io/badge/Paper-Read-00a3ee?style=flat-square)](https://noirwallet.blocsoc.in/paper)
![Status](https://img.shields.io/badge/Status-research%20prototype-yellow?style=flat-square)
![Firmware](https://img.shields.io/badge/Firmware-C-blue?style=flat-square&logo=c&logoColor=white)
![Desktop](https://img.shields.io/badge/Desktop-Python-3776ab?style=flat-square&logo=python&logoColor=white)
[![License](https://img.shields.io/badge/License-AGPL--3.0-blue?style=flat-square)](./LICENSE)

[Overview](#overview) • [Status](#status) • [V0 hardware](#v0-hardware) • [Getting started](#getting-started) • [Usage](#usage) • [HID protocol](#hid-protocol) • [V1](#v1-custom-board) • [Troubleshooting](#troubleshooting)

<img src="./v1/assets/top_back_view.png" alt="Concept render of the Noir Wallet V1 board" width="800">

<sub>V1 concept render</sub>

</div>

Noir Wallet is an open-source research project exploring low-cost hardware wallets. This repository contains the V0 STM32 firmware, a desktop companion for verifying an Ethereum address, the V1 board design, and the project's research papers.

> [!WARNING]
> Noir Wallet is a research prototype. Use disposable test phrases only. Do not use it with real funds. V0 derives keys on the MCU, and the current firmware does not sign transactions.

## Overview

- **V0** is a hand-wired prototype built on an STM32F401 BlackPill. It loads a test BIP-39 phrase on the device, derives an Ethereum address, and shares that address over USB HID after on-device approval.
- **Desktop companion** is a local Tkinter app that requests the address and lets you compare it with the device screen before copying.
- **V1** is a custom 75 × 30 mm board design targeting non-exportable signing keys and on-device transaction review.

## Status

| Area | State |
| --- | --- |
| V0 firmware | Builds. Account lifecycle and HID protocol pass host tests. On-device behavior of the current firmware is not yet verified. |
| Desktop companion | Passes tests against a simulated device. Live HID is not yet verified on hardware. |
| V0 USB identity | `0x1209:0x4E4B` for local research only. Allocation is unverified, so firmware distribution is deferred. |
| V1 schematic | Complete in KiCad 10. [ERC](./v1/PCB/wallet_v1/ERC.rpt) reports 0 errors and 0 warnings. |
| V1 PCB layout | Board outline only. No footprints placed. |
| V1 enclosure | Fusion CAD model done (top cover and bottom case). |
| V1 firmware | Not started. V0 UI and USB code are planned for reuse. |

Current engineering notes live in [`engineering/STATE.md`](./engineering/STATE.md) and [`engineering/ISSUES.md`](./engineering/ISSUES.md).

## V0 hardware

<div align="center">
  <img src="./v0/publication/images/architecture_schematic.png" alt="V0 hardware: STM32 BlackPill, OLED, keypad, and ATECC608A" width="560">
</div>

| Part | Details |
| --- | --- |
| MCU | WeAct STM32F401CCU6 BlackPill, 84 MHz, 64 KB SRAM, 256 KB flash, 25 MHz crystal |
| Secure element | ATECC608A at I2C address `0x60` |
| Display | SSD1306 128×64 OLED at I2C address `0x3C` |
| Input | Five active-low push buttons |
| Host link | USB HID through TinyUSB |

| Signal | Pin |
| --- | --- |
| I2C1 SCL / SDA | `PB6` / `PB7` |
| Left / Right | `PA7` / `PB0` |
| Up / Down | `PA6` / `PB10` |
| Center | `PB1` |

The pin map source of truth is [`gpio_map.h`](./v0/core/src/platform/gpio_map.h). Wiring details are in [`HARDWARE_SPECS.md`](./v0/schematics/HARDWARE_SPECS.md), and enclosure files are in [`v0/CAD/`](./v0/CAD/).

> [!NOTE]
> The OLED and ATECC608A share I2C1. The ATECC608A supplies a serial number and a demo-grade random path. It does not store the Ethereum key. Wallet creation is disabled because that entropy source is unverified. See [`ATECC-NOTES.md`](./v0/schematics/ATECC-NOTES.md).

## Getting started

### Prerequisites

- Git, Make, and GCC
- [PlatformIO Core](https://docs.platformio.org/en/latest/core/installation/index.html)
- Python 3 with Tkinter
- A V0 board and a USB data cable for hardware use

If `pio` is not on your `PATH`, add the PlatformIO environment:

```bash
export PATH="$HOME/.platformio/penv/bin:$PATH"
```

### Set up dependencies

TinyUSB is not stored in Git, and the vendored source entries under `src/trezor/` and `src/usb/tinyusb/` need to be symlinks into `lib/`. From the repository root:

```bash
git clone --depth 1 --branch 0.17.0 https://github.com/hathach/tinyusb.git v0/core/lib/tinyusb

python3 - <<'PY'
from pathlib import Path
root = Path("v0/core")
for folder in (root / "src/trezor", root / "src/usb/tinyusb"):
    for path in folder.glob("*.c"):
        if path.is_symlink():
            continue
        target = path.read_text().strip()
        path.unlink()
        path.symlink_to(target)
PY
```

### Run the tests

```bash
# Firmware host tests: crypto, account lifecycle, HID protocol
make -C v0/core -B
(cd v0/core && ./host_test && ./host_test_account && ./host_test_hid_proto)

# Desktop companion tests
(cd desktop && python3 -B -m unittest discover -v)
```

> [!NOTE]
> The desktop UI tests open a hidden Tk window, so they need a graphical display. They also write the public test address to the clipboard.

### Build and flash the firmware

```bash
cd v0/core
pio run
```

The image is written to `v0/core/.pio/build/blackpill_f401cc/firmware.bin`.

To enter DFU mode:

1. Hold **BOOT0**.
2. Press and release **NRST**, or replug USB while holding BOOT0.
3. Release **BOOT0**.
4. Confirm that `lsusb` lists `0483:df11`.

Then upload:

```bash
pio run -t upload
```

After the upload, press **NRST** without holding BOOT0. The OLED should show `NOIR V0 TEST ONLY`, and `lsusb` should list `1209:4e4b`.

## Usage

### Load a test account

1. On the device, choose **Load test words** and press Center to start.
2. Enter each of the 12 words:
   - **Up / Down** cycle through valid next letters.
   - **Right** adds the letter.
   - **Left** deletes a letter or returns to the previous word.
   - **Center** accepts the word.
3. Page through all four review pages with **Right**, then press **Center** to open Account 1.

The project uses this public test vector:

```text
test test test test test test test test test test test junk
0xf39fd6e51aad88f6f4ce6ab8827279cfffb92266
```

Addresses use the Ethereum path `m/44'/60'/0'/0/0` with an empty passphrase. The session lives in RAM and ends when you choose **End session**, after five minutes without button input, or when USB is disconnected.

### Compare the address on desktop

From the repository root:

```bash
PYTHONPATH=desktop python3 -m noir_companion
```

1. Click **Connect Noir**.
2. Click **View address**.
3. On the device, press and hold **Center** for 500 ms to share, or press **Left** to reject. The request expires after 30 seconds.
4. Compare the three address rows on both screens.
5. Click **Addresses match**, then **Copy address**. **Mismatch** clears the result and requires a new approval.

```text
Device                  Desktop
COMPARE ETH ADDRESS     Noir V0 · Test account 1
0xf39fd6e51aad          0xf39fd6e51aad
88f6f4ce6ab882          88f6f4ce6ab882
7279cfffb92266          7279cfffb92266
LEFT BACK               [Mismatch] [Addresses match]
```

The companion never asks for words or keys. It polls device status once per second while idle and drops the address if the account changes or the connection is lost. Copy checks the session again before writing to the clipboard.

`PYTHONPATH=desktop python3 -m noir_companion --simulate` opens the window against an in-process simulated device. The simulated window has no approval control, so an address request stays pending there.

## HID protocol

Firmware and desktop speak protocol version 2. Each message is one 64-byte HID report.

| Offset | Field |
| --- | --- |
| 0 | Version (`2`) |
| 1 | Command |
| 2–3 | Request ID, little-endian |
| 4 | Status |
| 5 | Payload length (max 58) |
| 6–63 | Payload, zero-padded |

| Command | Code | Payload |
| --- | --- | --- |
| Status | `0x01` | None |
| Request address | `0x02` | None |
| Cancel | `0x03` | None |
| Status response | `0x81` | 1-byte session generation |
| Address response | `0x82` | 20-byte address, sent only after approval |
| Error | `0x83` | None |

The definitions are in [`hid_proto.h`](./v0/core/src/usb/hid_proto.h) and [`proto.py`](./desktop/noir_companion/proto.py).

## V1 custom board

V1 is designed as a single 75 × 30 mm 4-layer PCB with a USB-C plug. The KiCad project is in [`v1/PCB/wallet_v1/`](./v1/PCB/wallet_v1/).

- MCU: STM32F411CEU6 (QFN-48)
- Secure element: NXP SE050C2HQ1 (HX2QFN20) with an SCP03 secure channel
- USB-C plug (USB 2.0), USBLC6-2SC6 ESD protection, AP2112K-3.3 LDO
- 128×64 OLED header, five UI buttons, reset, and SWD header

> [!IMPORTANT]
> The V1 part selection is unresolved. The schematic uses STM32F411CEU6 and SE050C2, while the [secure-element report](./v1/publication/secure-element-report.pdf) recommends SE051C2 with an STM32U5-class MCU and Microchip TA101 as a fallback.

Known caveats: the OLED and secure element share I2C1, so display traffic is visible on that bus, and U4 still needs a custom HX2QFN20 footprint.

<div align="center">
  <img src="./v1/assets/exploded_view.png" alt="V1 exploded concept render" width="560">
  <br><sub>V1 concept render</sub>
  <br><br>
  <img src="./v1/assets/CAD_ui.png" alt="V1 enclosure CAD" width="560">
  <br><br>
  <img src="./v1/assets/kicad_schematics.png" alt="V1 KiCad schematic" width="800">
</div>

## Repository layout

```text
.
├── v0/
│   ├── core/          # STM32F401 firmware, host tests, UI plans
│   ├── schematics/    # Wiring, pinout, and ATECC notes
│   ├── CAD/           # Enclosure source and STL files
│   ├── assets/        # Photos and diagrams
│   └── publication/   # V0 research paper
├── desktop/           # Python desktop companion and tests
├── v1/
│   ├── PCB/           # KiCad schematic and PCB projects
│   ├── assets/        # CAD, schematic, and concept images
│   └── publication/   # Secure-element selection report
└── engineering/       # Project state, decisions, issues, and test evidence
```

The V0 interaction design is described in [`UI_PLAN.md`](./v0/core/UI_PLAN.md) and [`UI_NEXT.md`](./v0/core/UI_NEXT.md).

## Troubleshooting

<details>
<summary><b><code>dfu-util</code> reports <code>LIBUSB_ERROR_ACCESS</code></b></summary>

Install the PlatformIO udev rules, then unplug and replug the board:

```bash
curl -fsSL https://raw.githubusercontent.com/platformio/platformio-core/develop/platformio/assets/system/99-platformio-udev.rules \
  | sudo tee /etc/udev/rules.d/99-platformio-udev.rules
sudo udevadm control --reload-rules
sudo udevadm trigger
```

Or flash once with elevated privileges from `v0/core`:

```bash
sudo "$HOME/.platformio/packages/tool-dfuutil/bin/dfu-util" \
  -d 0483:df11 -a 0 -s 0x08000000:leave \
  -D .pio/build/blackpill_f401cc/firmware.bin
```

</details>

<details>
<summary><b>The desktop companion cannot open the device</b></summary>

The companion uses the Python `hid` binding when installed and otherwise falls back to Linux hidraw. It only opens `0x1209:0x4E4B`. If access is denied, add a udev rule for that device:

```bash
echo 'KERNEL=="hidraw*", ATTRS{idVendor}=="1209", ATTRS{idProduct}=="4e4b", TAG+="uaccess"' \
  | sudo tee /etc/udev/rules.d/70-noir-wallet.rules
sudo udevadm control --reload-rules
sudo udevadm trigger
```

Then replug the board.

</details>

<details>
<summary><b>The companion reports incompatible firmware</b></summary>

Flash the firmware from the same revision as the desktop companion. Both must use HID protocol version 2.

</details>

## Resources

- [Noir Wallet website](https://noirwallet.blocsoc.in)
- V0 paper: [PDF](./v0/publication/paper.pdf) · [source](./v0/publication/paper.tex)
- V1 secure-element report: [PDF](./v1/publication/secure-element-report.pdf) · [source](./v1/publication/secure-element-report.tex)
- [STM32F401CC data sheet](https://www.st.com/resource/en/datasheet/stm32f401cc.pdf)
- [NXP SE050](https://www.nxp.com/products/SE050)
- [NXP EdgeLock SE051 data sheet](https://www.nxp.com/docs/en/data-sheet/SE051.pdf)
