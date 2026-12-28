#!/usr/bin/env python3

import argparse
import struct
import sys
from pathlib import Path
import hashlib

try:
    from cryptography.hazmat.primitives import hashes, serialization
    from cryptography.hazmat.primitives.asymmetric import ec, utils
except ImportError:
    hashes = serialization = ec = utils = None

IMAGE_HEADER_SIZE = 512
APP_MAX_SIZE = 48 * 1024 - IMAGE_HEADER_SIZE
SLOT_SIZE = 48 * 1024
HEADER_MAGIC = b"FWMG"
HEADER_VERSION = 2
APP_BASE = 0x08006200
PUBLIC_KEY_ID = bytes.fromhex("8b942ad6")
SRAM_BASE = 0x20000000
SRAM_END = 0x20009000
ALIGNMENT = 16
PADDED_PACKAGE_SIZE = 48 * 1024


def crc32(data: bytes) -> int:
    crc = 0xFFFFFFFF
    for byte in data:
        crc ^= byte
        for _ in range(8):
            crc = (crc >> 1) ^ 0xEDB88320 if (crc & 1) else (crc >> 1)
    return crc ^ 0xFFFFFFFF


def create_header(app: bytes, firmware_version: int,
                  security_counter: int,
                  private_key) -> bytes:
    if not app:
        raise ValueError("application image is empty")
    if len(app) > APP_MAX_SIZE:
        raise ValueError(
            f"application image is {len(app)} bytes; maximum is {APP_MAX_SIZE} bytes"
        )
    if not 0 <= firmware_version <= 0xFFFFFFFF:
        raise ValueError("firmware version must fit in a uint32")
    if not 0 <= security_counter <= 0xFFFFFFFF:
        raise ValueError("security counter must fit in a uint32")
    if private_key is None:
        raise ValueError("P-256 private key is required")

    header = bytearray(b"\xFF" * IMAGE_HEADER_SIZE)
    header[0:4] = HEADER_MAGIC
    struct.pack_into("<HH", header, 4, HEADER_VERSION, IMAGE_HEADER_SIZE)
    struct.pack_into("<I", header, 8, len(app))
    struct.pack_into("<I", header, 12, firmware_version)
    struct.pack_into("<I", header, 16, crc32(app))

    payload_sha256 = hashlib.sha256(app).digest()
    header[20:52] = payload_sha256
    header[116:120] = PUBLIC_KEY_ID
    struct.pack_into("<I", header, 120, security_counter)

    signed_message = (
        b"FWMGP256" +
        struct.pack("<IIII", firmware_version, len(app),
                    security_counter, int.from_bytes(PUBLIC_KEY_ID, "little")) +
        payload_sha256
    )
    signed_message_hash = hashlib.sha256(signed_message).digest()
    der_signature = private_key.sign(
        signed_message_hash,
        ec.ECDSA(utils.Prehashed(hashes.SHA256()))
    )
    r, s = utils.decode_dss_signature(der_signature)
    signature = r.to_bytes(32, "big") + s.to_bytes(32, "big")
    header[52:116] = signature

    struct.pack_into("<I", header, 508, crc32(header[:508]))
    verify_vector_table(app)
    return bytes(header)


def verify_package(package: bytes, public_key=None) -> tuple[int, int, int]:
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
    physical_size = len(package)
    exact_package_size = IMAGE_HEADER_SIZE + image_size
    if physical_size < exact_package_size:
        raise ValueError("package size is shorter than header plus image_size")
    if physical_size > SLOT_SIZE:
        raise ValueError(f"padded package exceeds Slot-B size: {SLOT_SIZE} bytes")

    security_counter = struct.unpack_from("<I", header, 120)[0]
    key_id = header[116:120]
    if key_id != PUBLIC_KEY_ID:
        raise ValueError("unrecognized public-key ID")

    if physical_size != exact_package_size:
        padding = package[exact_package_size:physical_size]
        if any(byte != 0xFF for byte in padding):
            raise ValueError("padded package tail must contain only 0xFF")

    if any(byte != 0xFF for byte in header[124:508]):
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

    payload_sha256 = header[20:52]
    actual_payload_sha256 = hashlib.sha256(app).digest()
    if payload_sha256 != actual_payload_sha256:
        raise ValueError("payload SHA-256 mismatch")

    signed_message = (
        b"FWMGP256" +
        struct.pack("<IIII", firmware_version, image_size,
                    security_counter, int.from_bytes(PUBLIC_KEY_ID, "little")) +
        actual_payload_sha256
    )
    signed_message_hash = hashlib.sha256(signed_message).digest()

    if public_key is not None:
        signature = header[52:116]
        r = int.from_bytes(signature[:32], "big")
        s = int.from_bytes(signature[32:], "big")
        der_signature = utils.encode_dss_signature(r, s)
        try:
            public_key.verify(
                der_signature,
                signed_message_hash,
                ec.ECDSA(utils.Prehashed(hashes.SHA256()))
            )
        except Exception as exc:
            raise ValueError("P-256 signature verification failed") from exc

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


def align_up(value: int, alignment: int) -> int:
    return (value + alignment - 1) & ~(alignment - 1)


def main() -> int:
    parser = argparse.ArgumentParser(description="Generate an STM32G070 P-256 firmware package")
    parser.add_argument("input", type=Path, help="application .bin file")
    parser.add_argument("-o", "--output", type=Path,
                        help="output package path")
    parser.add_argument("-v", "--firmware-version", type=lambda value: int(value, 0), default=0,
                        help="firmware version uint32")
    parser.add_argument("--security-counter", type=lambda value: int(value, 0), default=0,
                        help="monotonic security-counter value")
    parser.add_argument("--private-key", type=Path, required=True,
                        help="PEM P-256 private signing key")
    parser.add_argument("--verify", action="store_true", help="verify package and signature")
    parser.add_argument("--pad-to-slot", action="store_true",
                        help="pad complete package to 48 KB")
    args = parser.parse_args()

    try:
        if ec is None:
            raise ValueError("cryptography package is required for P-256 signing")

        private_key = serialization.load_pem_private_key(
            args.private_key.read_bytes(), password=None
        )
        if not isinstance(private_key, ec.EllipticCurvePrivateKey):
            raise ValueError("signing key is not an EC private key")
        if not isinstance(private_key.curve, ec.SECP256R1):
            raise ValueError("signing key must use P-256/secp256r1")

        app = args.input.read_bytes()
        verify_vector_table(app)
        header = create_header(app, args.firmware_version,
                               args.security_counter, private_key)
        package = header + app

        if not args.pad_to_slot:
            aligned_size = align_up(len(package), ALIGNMENT)
            package = package + b"\xFF" * (aligned_size - len(package))
        else:
            if len(package) > PADDED_PACKAGE_SIZE:
                raise ValueError(
                    f"package is {len(package)} bytes; maximum is {PADDED_PACKAGE_SIZE} bytes"
                )
            package = package + b"\xFF" * (PADDED_PACKAGE_SIZE - len(package))
        package = package[:SLOT_SIZE]

        if args.verify:
            verify_package(package, private_key.public_key())

        output = args.output
        if output is None:
            output = args.input.with_name(args.input.stem + "_slot_b.bin")
        output.write_bytes(package)

        print(f"Application size: {len(app)} bytes")
        print(f"Firmware version: {args.firmware_version}")
        print(f"Security counter: {args.security_counter}")
        print(f"Payload SHA-256:  {hashlib.sha256(app).hexdigest()}")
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
