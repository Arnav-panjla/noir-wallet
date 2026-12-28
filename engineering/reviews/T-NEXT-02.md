# T-NEXT-02 verification review

**Task id:** T-NEXT-02  
**Spec:** `engineering/tasks/T-NEXT-02.md` / `v0/core/UI_NEXT.md` §2  
**Snapshot id:** `engineering/results/T-NEXT-02-snapshot.txt` (9 paths)  
**Verifier date:** 2026-12-26  

## Snapshot match

Recomputed SHA-256 for all nine snapshot paths: **all MATCH** (identical to snapshot file).

## Commands run

```text
cd v0/core && make -B && ./host_test && ./host_test_account && ./host_test_hid_proto  → exit 0 (7 + 75 + 128 PASS)
cd desktop && python3 -B -m unittest discover -v                      → exit 0 (27 OK)
PATH=.../platformio/penv/bin cd v0/core && pio run                  → SUCCESS (RAM 5.9%, Flash 22.8%)
```

## Code inspection (snapshot files)

- Firmware `HID_PROTO_VERSION` 2; Status replies use `plen == 1` and `generation` only (`hid_proto.c` L135–138, L192–197). Address replies use `HID_PROTO_ADDR_LEN` 20 (`hid_proto.h`).
- **T-NEXT-01 deadline behavior retained:** `expire_if_needed` runs before queue drain; `HID_PROTO_TIMEOUT_MS` 30000; hold at 29999/30000 and Status-at-30010 tests present and passing in `host_test_hid_proto`.
- Firmware inbound queue held while `reply_ready` so Status cannot overwrite an unsent address/error (`hid_proto.c` L215–217).
- Desktop `VERSION = 2`; `STATUS_LEN = 1`; version mismatch → `ProtocolError("incompatible firmware")` → `INCOMPATIBLE` state (`proto.py`, `controller.py`).
- Status poll 1 Hz when idle; no automatic `CMD_REQUEST_ADDR` except `view_address()` (`controller.py` tick/view_address).
- Copy sends fresh Status and writes only when generation matches `_copy_generation` and `ST_READY` (`copy_address`, `_handle_status`).
- `HidrawTransport` / `HidApiTransport` prefix `b"\x00"` on write (`transport.py`).

## Verdict: **PASS**

Host/desktop evidence satisfies every acceptance criterion. Not board-verified.

### Criteria met

| Criterion | Evidence |
| --- | --- |
| Protocol v2 both ends | Headers/constants; `test_protocol_version_is_two`; `status ready version is 2` |
| Status payload = 1 gen byte | Firmware queue `&gen, 1`; desktop `STATUS_LEN`; generation lifecycle tests |
| Gen increments on open/reopen | `hid_proto_set_session`; `generation increments on reopen after close` |
| Address replies 20 bytes | `HID_PROTO_ADDR_LEN`; approval payload length tests |
| Version mismatch, no Copy | `test_version_mismatch_is_incompatible_firmware`; `copy_enabled` false |
| Stale Copy after `end_session` | `test_stale_copy_after_end_session_is_disabled` |
| Open account after connect → View | `test_open_account_after_connect_enables_view` |
| Copy rechecks Status + generation | `copy_address` + `_copy_pending` path; gap tests |
| Poll cannot steal approval id | `tick` skips when `_awaiting_id` set; firmware `reply_ready`; dedicated test |
| Never auto-request address | Only `view_address` sends `CMD_REQUEST_ADDR` |
| Reconnect → fresh compare | `session` bump on connect/disconnect; `test_reconnect_requires_fresh_comparison` |
| Report-ID prefix hidraw/hidapi | `test_hidraw_write_prefixes_report_id`, `test_hidapi_write_prefixes_report_id` |
| T-NEXT-01 host tests | Deadline/unplug/blocking-endpoint cases all PASS in rerun |
| Firmware builds | `pio run` SUCCESS on matching tree |

### Criteria missed

None.

### Unsupported executor claims

None; independent reruns and hash check align with `T-NEXT-02-exec.txt`.

### Unresolved / out of scope

- Physical device, live hidraw/hidapi smoke, and UI_NEXT §3 layout not verified (expected for this task).