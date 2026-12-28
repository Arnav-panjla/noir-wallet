"""Public address formatting. 0x plus 40 lowercase hex digits, 14/14/14 rows."""

from __future__ import annotations

from .proto import ADDR_LEN, ProtocolError

COPY_LEN = 42
ROW_LEN = 14


def format_copy_value(addr20: bytes) -> str:
    if addr20 is None or len(addr20) != ADDR_LEN:
        raise ProtocolError("wrong response length")
    value = "0x" + addr20.hex()
    if len(value) != COPY_LEN:
        raise ProtocolError("wrong response length")
    return value


def format_rows(addr20: bytes) -> tuple[str, str, str]:
    value = format_copy_value(addr20)
    rows = (value[0:14], value[14:28], value[28:42])
    if any(len(row) != ROW_LEN for row in rows):
        raise ProtocolError("address row length")
    return rows
