Import("env")
from pathlib import Path
import re

data = Path(env.subst("$PROJECT_DIR"), ".env").read_text()

def read_hex(name, length):
    match = re.search(r"^" + name + r"=([0-9A-Fa-f]{" + str(length) + r"})$", data, re.M)
    if not match:
        raise ValueError(f".env must contain {name} with {length} hexadecimal digits")
    return bytes.fromhex(match.group(1))

def c_bytes(value):
    return "{" + ",".join(f"0x{byte:02x}" for byte in value) + "}"

env.Append(CPPDEFINES=[
    ("APP_KEY_BYTES", c_bytes(read_hex("TTN_APP_KEY", 32))),
    ("DEV_EUI_BYTES", c_bytes(read_hex("TTN_DEV_EUI", 16)[::-1])),
    ("JOIN_EUI_BYTES", c_bytes(read_hex("TTN_JOIN_EUI", 16)[::-1])),
])
