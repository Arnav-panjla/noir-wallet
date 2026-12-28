"""Frozen Noir HID protocol: one 64-byte report per message."""

from __future__ import annotations

REPORT_LEN = 64
VERSION = 2
STATUS_LEN = 1
ADDR_LEN = 20
PAYLOAD_MAX = 58

CMD_STATUS = 0x01
CMD_REQUEST_ADDR = 0x02
CMD_CANCEL = 0x03
CMD_STATUS_RSP = 0x81
CMD_ADDR_RSP = 0x82
CMD_ERROR = 0x83

ST_NO_ACCOUNT = 0x00
ST_READY = 0x01
ST_PENDING = 0x02
ST_REJECTED = 0x03
ST_CANCELLED = 0x04
ST_TIMEOUT = 0x05
ST_MALFORMED_BUSY = 0x06
ST_NO_PENDING = 0x07

NOIR_VID = 0x1209
NOIR_PID = 0x4E4B
LEDGER_VID = 0x2C97


class ProtocolError(ValueError):
    """Report failed structural checks."""


def pack_request(cmd: int, request_id: int) -> bytes:
    if cmd not in (CMD_STATUS, CMD_REQUEST_ADDR, CMD_CANCEL):
        raise ProtocolError("unsupported host command")
    if not 0 <= request_id <= 0xFFFF:
        raise ProtocolError("request id out of range")
    report = bytearray(REPORT_LEN)
    report[0] = VERSION
    report[1] = cmd
    report[2] = request_id & 0xFF
    report[3] = (request_id >> 8) & 0xFF
    report[4] = 0
    report[5] = 0
    return bytes(report)


def pack_response(
    cmd: int,
    request_id: int,
    status: int,
    payload: bytes = b"",
) -> bytes:
    if len(payload) > PAYLOAD_MAX:
        raise ProtocolError("payload too long")
    report = bytearray(REPORT_LEN)
    report[0] = VERSION
    report[1] = cmd
    report[2] = request_id & 0xFF
    report[3] = (request_id >> 8) & 0xFF
    report[4] = status & 0xFF
    report[5] = len(payload)
    report[6 : 6 + len(payload)] = payload
    return bytes(report)


def unpack_report(report: bytes) -> dict:
    if report is None or len(report) != REPORT_LEN:
        raise ProtocolError("wrong response length")
    version = report[0]
    cmd = report[1]
    request_id = report[2] | (report[3] << 8)
    status = report[4]
    plen = report[5]
    if version != VERSION:
        raise ProtocolError("incompatible firmware")
    if plen > PAYLOAD_MAX:
        raise ProtocolError("wrong response length")
    if any(report[6 + plen :]):
        raise ProtocolError("unused bytes must be zero")
    payload = bytes(report[6 : 6 + plen])
    return {
        "version": version,
        "cmd": cmd,
        "request_id": request_id,
        "status": status,
        "payload_len": plen,
        "payload": payload,
    }
