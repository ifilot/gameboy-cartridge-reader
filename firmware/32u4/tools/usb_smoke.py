#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Read-only USB/CDC smoke test. Install pyserial before running."""
import argparse
import sys


def read_exact(port, length):
    data = bytearray()
    while len(data) < length:
        part = port.read(length - len(data))
        if not part:
            raise RuntimeError(f"USB timeout: received {len(data)} of {length} bytes")
        data.extend(part)
    return bytes(data)


def request(port, command, length):
    port.write(command)
    port.flush()
    echo = read_exact(port, 8)
    if echo != command:
        raise RuntimeError(f"Unexpected command echo: {echo!r}")
    return read_exact(port, length)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", help="COM port, e.g. COM5 or /dev/ttyACM0")
    parser.add_argument("--header", action="store_true", help="also read the cartridge header")
    args = parser.parse_args()
    try:
        import serial
        from serial.tools import list_ports
    except ImportError:
        parser.error("pyserial is required: python -m pip install pyserial")
    port_name = args.port
    if not port_name:
        ports = [p.device for p in list_ports.comports() if (p.vid, p.pid) == (0x2341, 0x0036)]
        if len(ports) != 1:
            parser.error(f"Expected one GBCR-compatible COM port; found {ports}. Use --port.")
        port_name = ports[0]
    with serial.Serial(port_name, 115200, timeout=2, write_timeout=2) as port:
        identity = request(port, b"READINFO", 16)
        if not identity.startswith(b"GBCR-AVR-V3.") or not identity.endswith(b"\0"):
            raise RuntimeError(f"Unexpected firmware identity: {identity!r}")
        stamp = request(port, b"COMPTIME", 32)
        error, diagnostic = request(port, b"STATUS00", 2)
        if error:
            raise RuntimeError(f"Firmware reports previous error {error}")
        print(f"PASS: {port_name}: {identity.rstrip(bytes([0])).decode('ascii')}")
        date = stamp[:16].split(bytes([0]), 1)[0].decode('ascii')
        time = stamp[16:].split(bytes([0]), 1)[0].decode('ascii')
        print(f"Build: {date} {time}; USB-only diagnostic: {bool(diagnostic)}")
        if args.header:
            if diagnostic:
                raise RuntimeError("The USB-only image does not access cartridge GPIO")
            header = request(port, b"READHDR0", 0x150)
            checksum = 0
            for byte in header[0x134:0x14D]:
                checksum = (checksum - byte - 1) & 0xFF
            if checksum != header[0x14D]:
                raise RuntimeError("Cartridge header checksum failed")
            title = header[0x134:0x143].split(bytes([0]), 1)[0].decode('ascii', errors='replace')
            print(f"PASS: cartridge header checksum; title: {title}")


if __name__ == "__main__":
    try:
        main()
    except Exception as error:
        print(f"FAIL: {error}", file=sys.stderr)
        sys.exit(1)
