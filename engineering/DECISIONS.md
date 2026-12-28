# Decisions

Record only accepted decisions. Proposed options stay in `engineering/ISSUES.md` or a task file.

## D-001 — Research prototype boundary

Date: 2026-12-26
Status: accepted from repository README

Noir Wallet V0/V1 work remains research-prototype work. Do not document or ship it as a production wallet.

## D-002 — Orchestration files

Date: 2026-12-26
Status: accepted for local setup

Local model routing lives in gitignored `.cursor/`. Persistent project memory lives in `engineering/`.

## D-003 — Worker models

Date: 2026-12-26
Status: accepted from user instruction

All worker tasks use `grok-4.7-medium` or `composer-2.5`. Verification uses Composer when Grok implemented the change.
