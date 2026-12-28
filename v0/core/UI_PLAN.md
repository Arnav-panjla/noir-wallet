# Noir V0 wallet access plan

[Next phase · Reliable address comparison](UI_NEXT.md) covers the follow-up work after the initial implementation.

**First milestone** — Open the same disposable Ethereum test account after a power cycle, approve sharing its public address on the wallet, and compare every character on the desktop. The wallet also works offline for address lookup.

Use the existing STM32F401, ATECC608A (as listed in [V0 hardware specs](../schematics/HARDWARE_SPECS.md)), 128×64 SSD1306, five buttons and USB HID. Confirm the chip marking on the actual board before relying on chip-specific behavior. No new parts.

## What changes for the user

Today Center on the splash screen generates a fresh mnemonic. The address follows four pages of words, Back from the address exposes the words again, and USB connection only indicates enumeration. There is no desktop client in this tree.

Proposed first run

1. Plug in the wallet. The desktop offers **Connect Noir**. Once connected it says **Open a test account on your device**. The OLED works even if the app is closed.
2. On the device choose **Load test words** or **New test wallet**. Never type words into the computer. Show **TEST ONLY** and **Lost on power off** before starting. Use only disposable test phrases.
3. Arrive at **Account 1**. Select **Show address** locally or choose **View address** on desktop. Only the desktop request triggers a sharing prompt.
4. Hold Center on the wallet to share. Compare the three rows on both screens. Choose **Addresses match** on desktop to enable **Copy address**, or **Mismatch** to clear the result and stop. Copy one continuous string.
5. Choose **End session** on the device to clear the account. Reopen with the same test words after power loss. Connecting, reconnecting and pressing Back never generate a new account.

## Firmware interaction

Keep the existing title, three body rows and footer. Use the 6-pixel character advance, maximum 20 characters per body row, and plain ASCII. Keep the selected item visible with a leading >. Move chip serial and USB registers into **Device info**. USB status should distinguish cable enumeration from an active desktop request.

```text
NOIR V0  TEST ONLY     ACCOUNT 1  TEST       SHARE ETH ADDRESS?
--------------------   --------------------  --------------------
> Load test words      > Show address        0x0123456789ab
  New test wallet        End session         cdef0123456789
  Device info            Device info         abcdef01234567
--------------------   --------------------  --------------------
UP DN         OK SEL   UP DN         OK SEL  LEFT NO     HOLD OK
```

- **Up/Down** move selection, **Left** backs out or rejects, **Right** advances a page, **Center** selects. Show only valid actions in the footer. On the sharing screen require a fresh Center press followed by the existing 500 ms long-press event. Ignore an already-held button and consume its release. A tap never approves.
- **Load test words** uses the existing BIP-39 English list. Show word number, prefix and candidate. Up/Down cycles valid next letters, Right adds a letter, Left deletes or revisits the previous word. Center accepts a complete word or a unique match shown in full. Support short words that are prefixes of longer words. Validate all 12 words and checksum before deriving. On failure offer review or cancel.
- **New test wallet** requires an explicit hold after the warning. Keep three numbered words per page, require visiting all four pages, then check two word positions with on-device choices. Allow review before finishing. If the entropy source is unverified or fails, disable creation and keep test import available. Never claim a serial number verifies authenticity.
- **Account 1** uses the existing Ethereum path `m/44'/60'/0'/0/0` with empty passphrase. Keep only the public address after derivation and backup review. Clear temporary secrets and display buffers on success, error and cancellation. Left from address returns to Account 1.
- End the session on explicit exit, USB unmount or five minutes without physical input. Clear sensitive setup screens on timeout. Desktop polling cannot extend a session. Do not enable the raw entropy field in `src/app/storage.h`. Persistent unlock needs a separate storage design.

## Desktop companion

Start with a local desktop window using Python Tkinter and a HID binding, targeting Linux first. Keep it offline. Use a single pane, keyboard focus, readable status text and a fixed-width address. No seed, passcode or private-key inputs. No automatic clipboard writes, saved account history or background queries.

```text
Noir V0                                    Connected
Test account 1                             Ethereum
m/44'/60'/0'/0/0

Compare all three rows with the wallet
   0x0123456789ab
   cdef0123456789
   abcdef01234567

[ Mismatch ]    [ Addresses match ]   [ Copy address ]
```

| State | Desktop action |
| --- | --- |
| Disconnected | Connect Noir. If absent, suggest checking the USB data cable. |
| Permission denied or incompatible firmware | Explain which condition occurred and offer Retry. |
| Connected, no account | Show device setup instructions. Disable View address. |
| Account ready | Enable View address. Keep the address hidden until approved. |
| Pending | Show “Hold Center on Noir to share, or press Left to reject” and Cancel. |
| Rejected, cancelled or timed out | Clear pending data. Allow a fresh request without reopening the account. |
| Mismatch, disconnect or session end | Clear address and copy permission immediately. Require a fresh comparison. |

## Build order and acceptance checks

1. **OLED navigation and account lifecycle** — Update `src/main.c` and `src/ui/screens.c`, reuse button events, dirty redraw and wallet helpers. Bound menu labels and visible rows. Test with a public test vector in `test/test_wallet.c`. Verify identical addresses after re-entry, invalid checksum handling, no accidental generation, and no route back to words from Account 1.
2. **USB bridge** — Replace the discard in `src/usb/hid_callbacks.c`. Use a distinct Noir descriptor in `src/usb/usb_descriptors.c`, verify ID allocation before distribution and avoid matching Ledger devices. Use one fixed 64-byte report per message with version, command, request ID, status, length and payload. Support Status, Request address and Cancel only. Status returns session state without account data. Return exactly 20 address bytes only after approval. Queue one request in the main loop, keep servicing TinyUSB, reject malformed or concurrent requests and expire after 30 seconds. Cancel on session changes. Test held buttons, rejection, cancellation, late replies and unplug during approval.
3. **Desktop** — Add `desktop/` with a simulated transport for UI tests, then exercise the same states against V0. Match responses to the current request and session. Format lowercase hex with 0x into three 14-character rows on both screens. Test leading zeroes, wrong lengths, copy gating, mismatch and reconnect. Verify the copied value contains exactly 42 characters.
4. **Board walkthrough** — Run host tests and PlatformIO build. On hardware check every footer for clipping, complete both setup paths, power-cycle and reload the test account, then compare and copy. Verify USB captures contain only protocol metadata and approved public data. Confirm no words appear in desktop logs.

**Deferred** — Real funds, persistent PIN unlock, signing, sending and network balances. This first version gives read-only access. The current firmware does not establish a production custody or signing flow.
