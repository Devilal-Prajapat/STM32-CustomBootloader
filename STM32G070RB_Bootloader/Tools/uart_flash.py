#!/usr/bin/env python3

import argparse
import struct
import sys
import time
from pathlib import Path

try:
    import serial
except ImportError:
    print("Error: pyserial is required (pip install pyserial)", file=sys.stderr)
    raise SystemExit(2)

try:
    from .firmware_package import verify_package
except ImportError:
    from firmware_package import verify_package

CHUNK_SIZE = 128
FWUP_TRIGGER = b"?"


def write_exact(port: serial.Serial, data: bytes, description: str) -> None:
    written = port.write(data)
    port.flush()
    if written != len(data):
        raise RuntimeError(f"failed to write {description}: wrote {written}/{len(data)} bytes")


def read_response(port: serial.Serial, timeout_seconds: float) -> str:
    port.timeout = timeout_seconds
    response = port.readline()
    if not response:
        return ""
    return response.decode("ascii", errors="replace").strip()


def wait_for_line(port: serial.Serial, expected: str, timeout_seconds: float) -> str:
    deadline = time.monotonic() + timeout_seconds
    while time.monotonic() <= deadline:
        try:
            line = read_response(port, max(0.05, deadline - time.monotonic()))
        except TimeoutError:
            continue
        if line == expected:
            return line
        if line:
            print(f"UART log: {line}")
    raise TimeoutError(f"timed out waiting for {expected!r}")


def flash_package(port_name: str,
                  baud: int,
                  package_path: Path,
                  timeout_seconds: float) -> None:
    package = package_path.read_bytes()
    verify_package(package)

    if len(package) > 48 * 1024:
        raise ValueError("package exceeds maximum staged size: 48 KB Slot-B capacity")

    with serial.Serial(port_name, baud, timeout=timeout_seconds,
                       rtscts=False, dsrdtr=False) as port:
        port.dtr = False
        port.rts = False
        time.sleep(0.2)
        port.reset_input_buffer()
        port.reset_output_buffer()

        deadline = time.monotonic() + timeout_seconds
        while time.monotonic() < deadline:
            write_exact(port, FWUP_TRIGGER, "UART update trigger")
            port.timeout = 0.25
            port.flush()
            response = port.readline()
            if response:
                line = response.decode("ascii", errors="replace").strip()
                if line:
                    print(f"UART log: {line}")
                if line == "FWUP?":
                    break
            time.sleep(0.05)
        else:
            raise TimeoutError("timed out waiting for 'FWUP?' after trigger retries")

        write_exact(port, b"FWUP", "UART handshake")

        wait_for_line(port, "SIZE", timeout_seconds)
        size_bytes = struct.pack("<I", len(package))
        write_exact(port, size_bytes, "package size")

        wait_for_line(port, "READY", timeout_seconds)

        for offset in range(0, len(package), CHUNK_SIZE):
            chunk = package[offset:offset + CHUNK_SIZE]
            write_exact(port, chunk, f"chunk at offset {offset}")
            wait_for_line(port, "OK", timeout_seconds)
            print(f"Staged {offset + len(chunk)}/{len(package)} bytes")

        wait_for_line(port, "DONE", timeout_seconds)


def main() -> int:
    parser = argparse.ArgumentParser(description="Upload a validated firmware package to Slot B over UART2")
    parser.add_argument("package", type=Path, help="input package .bin created by firmware_package.py")
    parser.add_argument("--port", required=True, help="serial port, for example COM4")
    parser.add_argument("--baud", type=int, default=115200, help="UART baud rate (default: 115200)")
    parser.add_argument("--timeout", type=float, default=5.0, help="line/chunk timeout in seconds")
    args = parser.parse_args()

    try:
        if not args.package.is_file():
            raise FileNotFoundError(f"package not found: {args.package}")
        flash_package(args.port, args.baud, args.package, args.timeout)
        print("Package staged and validated by the application.")
        print("No reset or installation was initiated by this tool.")
        return 0
    except (FileNotFoundError, OSError, serial.SerialException,
            TimeoutError, RuntimeError, ValueError) as exc:
        print(f"Error: {exc}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
