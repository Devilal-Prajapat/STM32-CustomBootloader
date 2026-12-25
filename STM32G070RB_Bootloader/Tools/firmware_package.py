#!/usr/bin/env python3

import argparse
import struct
import sys
from pathlib import Path

IMAGE_HEADER_SIZE = 512
APP_MAX_SIZE = 48 * 1024
HEADER_MAGIC = b"FWMG"
HEADER_VERSION = 1
APP_BASE = 0x08003200
SRAM_BASE = 0x20000000
SRAM_END = 0x20009000


def crc32(data: bytes) -> int:
    crc = 0xFFFFFFFF
    for byte in data:
        crc ^= byte
        for _ in range(8):
            crc = (crc >> 1) ^ 0xEDB88320 if (crc & 1) else (crc >> 1)
    return crc ^ 0xFFFFFFFF


def create_header(app: bytes, firmware_version: int) -> bytes:
    if not app:
        raise ValueError("application image is empty")
    if len(app) > APP_MAX_SIZE:
        raise ValueError(
            f"application image is {len(app)} bytes; maximum is {APP_MAX_SIZE} bytes"
        )
    if not 0 <= firmware_version <= 0xFFFFFFFF:
        raise ValueError("firmware version must fit in a uint32")

    header = bytearray(b"\xFF" * IMAGE_HEADER_SIZE)
    header[0:4] = HEADER_MAGIC
    struct.pack_into("<HH", header, 4, HEADER_VERSION, IMAGE_HEADER_SIZE)
    struct.pack_into("<I", header, 8, len(app))
    struct.pack_into("<I", header, 12, firmware_version)
    struct.pack_into("<I", header, 16, crc32(app))
    struct.pack_into("<I", header, 508, crc32(header[:508]))
    verify_vector_table(app)
    return bytes(header)


def verify_package(package: bytes) -> tuple[int, int, int]:
    if len(package) < IMAGE_HEADER_SIZE:
        raise ValueError("package is shorter than the 512-byte header")

    header = package[:IMAGE_HEADER_SIZE]
    if header[0:4] != HEADER_MAGIC:
        raise ValueError("invalid header magic")

    header_version, header_size = struct.unpack_from("<HH", header, 4)
    if header_version != HEADER_VERSION:
        raise ValueError(f"unsupported header version: {header_version}")
    if header_size != IMAGE_HEADER_SIZE:
        raise ValueError(f"invalid header size: {header_size}")

    image_size = struct.unpack_from("<I", header, 8)[0]
    firmware_version = struct.unpack_from("<I", header, 12)[0]
    stored_image_crc = struct.unpack_from("<I", header, 16)[0]
    stored_header_crc = struct.unpack_from("<I", header, 508)[0]

    if image_size == 0 or image_size > APP_MAX_SIZE:
        raise ValueError(f"invalid application image size: {image_size}")
    if len(package) != IMAGE_HEADER_SIZE + image_size:
        raise ValueError("package size does not match image_size")

    if any(byte != 0xFF for byte in header[20:508]):
        raise ValueError("reserved header bytes must be 0xFF")

    actual_header_crc = crc32(header[:508])
    if actual_header_crc != stored_header_crc:
        raise ValueError(
            f"header CRC mismatch: stored=0x{stored_header_crc:08X}, "
            f"actual=0x{actual_header_crc:08X}"
        )

    app = package[IMAGE_HEADER_SIZE:IMAGE_HEADER_SIZE + image_size]
    verify_vector_table(app)
    actual_image_crc = crc32(app)
    if actual_image_crc != stored_image_crc:
        raise ValueError(
            f"application CRC mismatch: stored=0x{stored_image_crc:08X}, "
            f"actual=0x{actual_image_crc:08X}"
        )

    return image_size, firmware_version, actual_image_crc


def verify_vector_table(app: bytes) -> None:
    if len(app) < 8:
        raise ValueError("application is too small for vector table")

    initial_msp, reset_vector = struct.unpack_from("<II", app, 0)

    if not SRAM_BASE <= initial_msp <= SRAM_END:
        raise ValueError(f"invalid initial MSP: 0x{initial_msp:08X}")
    if initial_msp & 0x7:
        raise ValueError("initial MSP must be 8-byte aligned")
    if not (reset_vector & 1):
        raise ValueError("Reset_Handler must have Thumb bit set")

    reset_handler = reset_vector & ~1
    if not APP_BASE <= reset_handler < APP_BASE + len(app):
        raise ValueError(f"Reset_Handler outside application: 0x{reset_vector:08X}")


def main() -> int:
    parser = argparse.ArgumentParser(description="Generate an STM32G070 CRC firmware package")
    parser.add_argument("input", type=Path, help="application .bin file")
    parser.add_argument("-o", "--output", type=Path,
                        help="output file, preferably .bin (default: <input-stem>_slot.bin)")
    parser.add_argument("-v", "--firmware-version", type=lambda value: int(value, 0), default=0,
                        help="firmware version uint32 (default: 0)")
    parser.add_argument("--verify", action="store_true", help="verify the generated package")
    args = parser.parse_args()

    try:
        app = args.input.read_bytes()
        verify_vector_table(app)
        header = create_header(app, args.firmware_version)
        package = header + app

        if args.verify:
            verify_package(package)

        output = args.output
        if output is None:
            output = args.input.with_name(args.input.stem + "_slot.bin")
        output.write_bytes(package)

        image_crc = struct.unpack_from("<I", header, 16)[0]
        header_crc = struct.unpack_from("<I", header, 508)[0]
        print(f"Application size: {len(app)} bytes")
        print(f"Firmware version: {args.firmware_version}")
        print(f"Application CRC: 0x{image_crc:08X}")
        print(f"Header CRC:       0x{header_crc:08X}")
        print(f"Package size:     {len(package)} bytes")
        print(f"Output:           {output}")

        if args.verify:
            print("Package verification: PASS")

        return 0
    except (OSError, ValueError) as exc:
        print(f"Error: {exc}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
