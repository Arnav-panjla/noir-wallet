# Reusable prompts

Use these in Cursor. Keep `.cursor/` local. Activate orchestration with `@orchestrator` and GPT-6.2 Medium selected.

## GPT: start or resume orchestration

```text
@orchestrator

You are the Noir Wallet principal. Reconstruct state from engineering/STATE.md, engineering/ROADMAP.md, engineering/ARCHITECTURE.md, engineering/DECISIONS.md, engineering/ISSUES.md, and engineering/MODEL_ROUTING.md. Do not load the whole repository.

Objective for this session: <one sentence>.
Bound: at most 4 iterations. No firmware flash, no ATECC config lock, no USB VID/PID change, no V1 part-choice rewrite unless I explicitly approve it.

Pick the cheapest adequate mode. Delegate with the task template in engineering/tasks/TEMPLATE.md. Do not implement worker tasks yourself. If delegation fails, stop and report it.

After each iteration, update engineering/STATE.md from evidence files only. Distinguish observed, assumed, host-tested, firmware-built, and hardware-verified. End with verified facts, open issues, and the next task id.
```

## Research

```text
@orchestrator

Mode C research question: <question>.
Launch research-literature, research-adversary, and one Grok worker independently. Do not show them each other's conclusions. Ask each for observed facts, assumptions, and a falsifying check. Synthesize, then stop unless I approve implementation.
```

## Implementation

```text
@orchestrator

Mode B task: <objective>.
Write acceptance criteria first. Delegate implementation to worker-implementer or worker-hardware. Then run the named tests through worker-executor. Then send worker-verifier a snapshot hash and the acceptance criteria. Accept only on PASS with evidence.
```

## Debug

```text
@orchestrator

Failure: <symptom>.
Have worker-executor reproduce with the exact command and save engineering/results/<id>.txt. Then send worker-implementer or worker-hardware the failing evidence, permitted files, and a stop condition. Do not guess a fix in the parent session. Verify independently after the patch.
```

## Audit

```text
@orchestrator

Mode D audit of <scope>.
Launch worker-verifier and research-adversary independently on the same snapshot. Ask for critical/major/minor findings with file evidence. Synthesize. Do not patch during the audit.
```

## Bounded autonomous development

```text
@orchestrator

High-level objective: <objective>.
You may run up to 4 iterations without asking me, inside current architecture. Stop on critical verification failure, delegation failure, a one-way hardware action, a part-choice conflict, or no useful next action. Update engineering state after each iteration. Do not start signing, real-fund, or persistent-seed work.
```
