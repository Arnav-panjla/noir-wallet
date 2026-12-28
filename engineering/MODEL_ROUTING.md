# Model routing

Parent: GPT-6.2 Medium, picker slug `gpt-6.2-sol-medium`. This file does not pin the parent. There is no GPT subagent.

Use only these identifiers:

| Agent | Role | Model | Writes |
|---|---|---|---|
| `worker-implementer` | Firmware, protocol, crypto, host tools, hard debug | `grok-4.7-medium` | Assigned files only |
| `worker-hardware` | Schematic, PCB, footprints, pin-map, bring-up | `grok-4.7-medium` | Assigned files only |
| `worker-executor` | Builds, host tests, ERC/DRC commands, mechanical edits, docs | `composer-2.5` | Assigned files and evidence |
| `worker-verifier` | Independent review of a named snapshot | `composer-2.5` | Assigned review file only |
| `research-literature` | Datasheets, standards, papers | `grok-4.7-medium` | No, unless a literature note path is assigned |
| `research-adversary` | Threat-model and architecture challenge | `grok-4.7-medium` | No |

Prefer medium effort. Escalate only when a medium pass fails on a hard conceptual or security problem. Do not invent identifiers. Frontmatter does not prove which model ran; check the Cursor usage dashboard when routing matters.

## Modes

| Mode | When | Who runs |
|---|---|---|
| A Fast | Docs, pin comments, mechanical fixes, test runs | Composer, or Grok if the edit is not mechanical. Then named tests. |
| B Standard | Firmware feature, HID protocol, crypto path, PCB edit | Grok implementer or hardware worker, then Composer verifier. |
| C Deep | SE/MCU architecture, signing design, unexplained security plateau | Two Grok researchers independently, parent synthesis, then Mode B. |
| D Audit | USB protocol freeze, key handling, schematic freeze, release review | Composer verifier + Grok adversary independently, parent synthesis. |

Independent researchers start without each other's conclusions.

## Cost rules

- Do not load `.pio/`, KiCad backups, vendored library trees, or full PCB files into parent context.
- Give workers file paths and line ranges.
- Store transcripts under `engineering/results/` and reviews under `engineering/reviews/`.
- One firmware writer and one hardware writer may run together if they do not share files.
- Do not run two writers on `v0/core/src/main.c`, `gpio_map.h`, or the same KiCad file.
