# T-NEXT-04 — UI_NEXT section 4 software verification

Mode: A
Spec: `v0/core/UI_NEXT.md` section 4
Depends on: T-NEXT-01, T-NEXT-02, T-NEXT-03 PASS
Executor: `worker-executor` (`composer-2.5`)
Verifier: `worker-verifier` (`composer-2.5`)

## Objective

Rerun the UI_NEXT section 4 software commands on the current tree and record firmware revision, backends, and results. Do not close the board walkthrough.

## Commands

From `v0/core`:

```sh
make -B && ./host_test && ./host_test_account && ./host_test_hid_proto
(cd ../../desktop && python3 -B -m unittest discover -v)
export PATH="$HOME/.platformio/penv/bin:$PATH" && pio run
```

Also record:

- `git rev-parse HEAD`
- `sha256sum -c engineering/results/T-NEXT-04-snapshot.txt` from the repo root
- `lsusb` if available, without opening, flashing, or talking to any device
- `HID_PROTO_VERSION` from `v0/core/src/usb/hid_proto.h`
- USB VID/PID from `v0/core/src/usb/usb_descriptors.c` (read only)

## Files permitted to change

- `engineering/results/T-NEXT-04-exec.txt`
- `engineering/results/T-NEXT-04-snapshot.txt` (executor must not edit; verifier recomputes)
- `engineering/reviews/T-NEXT-04.md` (verifier only)

No firmware, desktop, or test source edits.

## Constraints

- Do not flash hardware.
- Do not lock ATECC.
- Do not change USB VID/PID.
- Do not start signing, persistent unlock, or real-fund work.
- Public test vectors only.
- Board walkthrough items 1–5 cannot be marked hardware-verified without a physical V0 session and user-observed results.

## Acceptance criteria

- Snapshot hashes match before and after the run.
- Host tests ALL PASS.
- Desktop unittest OK.
- `pio run` SUCCESS.
- Protocol version remains 2.
- Local research USB identity remains `0x1209:0x4E4B`.
- Evidence states that board walkthrough items 1–5 are untested unless a physical run was actually performed in this assignment. This assignment does not perform that run.
- USB identity allocation remains unverified; distribution stays deferred.

## Snapshot

`engineering/results/T-NEXT-04-snapshot.txt`
