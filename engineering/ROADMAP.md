# Roadmap

This is the working order, not a commitment. The user chooses the active objective.

## Now

1. Keep V0 honest: research prototype, MCU-derived keys, HID receive path incomplete.
2. Resolve or explicitly park the V1 part conflict: schematic SE050C2 + STM32F411 versus report SE051C2 + STM32U5.
3. If V0 user-facing work is selected, follow `v0/core/UI_PLAN.md` and the `v0/core/UI_NEXT.md` follow-up. Software items are host/desktop/firmware-build verified. Board walkthrough remains open.

## Next, if V0 read-only access is the goal

1. OLED navigation and account lifecycle.
2. Distinct Noir HID protocol. Do not ship Ledger USB IDs.
3. Local desktop companion with no seed input.
4. Board walkthrough with public test vectors only.

## Later

- Production signing with on-device review of the exact payload.
- Non-exportable SE keys and protected MCU-SE channel.
- Persistent storage that does not keep raw seed entropy in MCU flash.
- V1 PCB placement, routing, DRC, and bring-up.
- V1 firmware port from V0 UI/USB after the board exists.

## Out of scope unless the user opens it

- Real funds
- Claiming certified entropy or production custody
- Locking ATECC config without an explicit one-way-door approval
- Treating V0 as the V1 security architecture
