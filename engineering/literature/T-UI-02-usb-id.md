# T-UI-02 USB identity check

Date: 2026-12-26
Researcher: Grok literature pass. Ask mode blocked the researcher from writing this file; the principal recorded the returned findings.

## Result

`0x1209:0x4E4B` is **UNVERIFIED**. It was absent from the retrieved pid.codes VID 1209 list and PID list. `https://pid.codes/1209/4E4B/` returned 404.

Distribution is blocked until a retrieved allocation names this project.

## Local research decision

Use `0x1209:0x4E4B` with manufacturer `Noir` and product `Noir V0` for local research firmware only. Do not advertise Ledger `0x2C97:0x5011` or Ledger strings. Do not reuse nearby allocated PIDs `4E42` or `4E4E`.

## Sources retrieved 2026-12-26

- pid.codes homepage, https://pid.codes/ — page read. pid.codes assigns PIDs on VIDs it owns to open-source hardware projects. Not USB-IF endorsed.
- pid.codes howto, https://pid.codes/howto/ — page read. Request an unused PID; public repo and recognized open-source license required.
- VID 1209 list, https://pid.codes/1209/ — page read. Nearby entries include `4E42` and `4E4E` for noknok. `4E4B` absent.
- PID list, https://pid.codes/pids/ — page read. Same gap.
- Ledger identifiers, https://developers.ledger.com/docs/device-interaction/dmk-ts/references/identifiers — page read. USB Vendor ID `0x2c97`.
- LedgerHQ ledgerjs devices index — page read. Nano S Plus product ID bytes yield `0x5011` with HID.
