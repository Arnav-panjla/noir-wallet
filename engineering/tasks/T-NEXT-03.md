# T-NEXT-03 — Keep both addresses visible together

Mode: B
Spec: `v0/core/UI_NEXT.md` section 3
Depends on: T-NEXT-02 PASS
Implementer: `worker-implementer` (`grok-4.7-medium`)
Verifier: `worker-verifier` (`composer-2.5`)

## Objective

After approval, keep the same three address rows visible on both screens so the user can compare all 42 characters without reopening a menu.

## Frozen UI

OLED after approval:

```text
COMPARE ETH ADDRESS
0xf39fd6e51aad
88f6f4ce6ab882
7279cfffb92266
LEFT BACK
```

Desktop compare/matched view uses the same three rows. Keep rows fixed-width. Copied address stays on one line.

Public test vector only: `f39fd6e51aad88f6f4ce6ab8827279cfffb92266`

## Firmware rules

- Reuse existing 14/14/14 rendering and footer helpers.
- After approval, keep the three rows visible. Change title and footer only.
- Left returns to Account 1.
- Rejection, cancellation, or timeout returns to the previous screen.
- Preserve the five-minute idle limit and T-NEXT-01/02 protocol behavior.

## Desktop rules

- Replace the seven-button strip with actions for the current step only.

| State | Visible actions |
|---|---|
| Disconnected or connection failed | Connect Noir or Retry |
| Waiting for account | Show “Load test words on Noir” |
| Ready | View address |
| Awaiting physical approval | Cancel and show remaining time |
| Comparing | Mismatch, Addresses match |
| Matched | Mismatch, Copy address |

- Move keyboard focus to the next safe action, never automatically to confirmation.
- Mismatch clears the desktop address and requires a new device approval.
- A cancelled request must ignore late approval.
- Display “Copied” only after the clipboard write succeeds.
- Keep T-NEXT-02 polling, generation checks, and Copy invalidation.

## Files permitted to change

- `v0/core/src/main.c`
- `v0/core/src/ui/screens.c`, `screens.h` if needed
- `v0/core/src/app/account.c`, `account.h` if Left/back after compare needs it
- `desktop/noir_companion/ui.py`, `controller.py`
- `desktop/tests/test_companion.py` and any new desktop UI-logic tests
- `engineering/results/T-NEXT-03-implementer.txt`
- `engineering/results/T-NEXT-03-snapshot.txt`

## Constraints

- No protocol version change.
- No signing, flash persistence, or USB VID/PID change.
- Do not flash hardware.
- Public test vector only.

## Required tests

- Desktop: leading zeroes, keyboard navigation, long error messages, state-specific actions, Copy only after match, Copied only after successful clipboard write, cancel ignores late approval, mismatch requires new approval.
- Firmware host tests still pass.
- `pio run` succeeds.

## Acceptance criteria

- After approval, both sides can show the same three 14-character rows.
- OLED title/footer match the frozen compare screen.
- Desktop shows only the actions for the current step.
- Focus never lands automatically on Addresses match.
- UI_NEXT section 3 pass conditions are tested as far as host/desktop tests allow.
- Existing host and desktop tests still pass.
