import struct
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
import zlib

from Tools.firmware_package import (
    APP_MAX_SIZE,
    crc32,
    create_header,
    verify_package,
    verify_vector_table,
)


def make_valid_app(size=64):
    app = bytearray(size)
    struct.pack_into("<I", app, 0, 0x20009000)
    struct.pack_into("<I", app, 4, 0x08003201)
    return bytes(app)


class FirmwarePackageTests(unittest.TestCase):
    def test_crc_known_answer(self):
        self.assertEqual(crc32(b"123456789"), 0xCBF43926)

    def test_empty_crc(self):
        self.assertEqual(crc32(b""), 0x00000000)

    def test_header_and_verify(self):
        app = make_valid_app(64)
        header = create_header(app, 7)

        self.assertEqual(header[:4], b"FWMG")
        self.assertEqual(struct.unpack_from("<HH", header, 4), (1, 512))
        self.assertEqual(struct.unpack_from("<I", header, 8)[0], len(app))
        self.assertEqual(struct.unpack_from("<I", header, 12)[0], 7)
        self.assertTrue(all(byte == 0xFF for byte in header[20:508]))

        package = header + app
        self.assertEqual(package[512:], app)
        image_size, firmware_version, image_crc = verify_package(package)
        self.assertEqual(image_size, len(app))
        self.assertEqual(firmware_version, 7)
        self.assertEqual(image_crc, crc32(app))

    def test_reject_oversize_application(self):
        with self.assertRaises(ValueError):
            create_header(b"A" * (APP_MAX_SIZE + 1), 1)

    def test_reject_corrupt_application_crc(self):
        app = make_valid_app(64)
        package = bytearray(create_header(app, 1) + app)
        package[512] ^= 0x01
        with self.assertRaises(ValueError):
            verify_package(bytes(package))

    def test_reject_trailing_package_data(self):
        app = make_valid_app(64)
        package = create_header(app, 1) + app + b"EXTRA"
        with self.assertRaisesRegex(ValueError, "package size"):
            verify_package(package)

    def test_reject_reserved_bytes_not_ff(self):
        app = make_valid_app(64)
        package = bytearray(create_header(app, 1) + app)
        package[20] = 0x00
        with self.assertRaisesRegex(ValueError, "reserved header"):
            verify_package(bytes(package))

    def test_reject_malformed_header_fields(self):
        app = make_valid_app(64)

        for offset, value in ((0, ord("X")), (4, 2), (6, 511), (8, 0), (8, APP_MAX_SIZE + 1)):
            package = bytearray(create_header(app, 1) + app)
            if offset == 0:
                package[offset] = value
            elif offset in (4, 6):
                struct.pack_into("<H", package, offset, value)
            else:
                struct.pack_into("<I", package, offset, value)
            with self.assertRaises(ValueError):
                verify_package(bytes(package))

    def test_reject_invalid_application_vectors(self):
        app = bytearray(make_valid_app(64))

        struct.pack_into("<I", app, 0, 0x1FFFFFFF)
        with self.assertRaises(ValueError):
            create_header(bytes(app), 1)

        app = bytearray(make_valid_app(64))
        struct.pack_into("<I", app, 0, 0x20000001)
        with self.assertRaises(ValueError):
            create_header(bytes(app), 1)

        app = bytearray(make_valid_app(64))
        struct.pack_into("<I", app, 4, 0x08003200)
        with self.assertRaises(ValueError):
            create_header(bytes(app), 1)

        app = bytearray(make_valid_app(64))
        struct.pack_into("<I", app, 4, 0x08003241)
        with self.assertRaises(ValueError):
            create_header(bytes(app), 1)

    def test_crc_matches_zlib(self):
        for data in (b"", b"123456789", bytes(range(256)), make_valid_app(64)):
            self.assertEqual(crc32(data), zlib.crc32(data))

    def test_minimum_application_size(self):
        app = make_valid_app(8)
        header = create_header(app, 0)
        package = header + app
        with self.assertRaises(ValueError):
            verify_package(package[:511])
        with self.assertRaises(ValueError):
            verify_package(package[:-1])
        image_size, firmware_version, _ = verify_package(package)
        self.assertEqual(image_size, 8)
        self.assertEqual(firmware_version, 0)

    def test_maximum_application_size(self):
        app = make_valid_app(APP_MAX_SIZE)
        package = create_header(app, 0xFFFFFFFF) + app
        image_size, firmware_version, _ = verify_package(package)
        self.assertEqual(image_size, APP_MAX_SIZE)
        self.assertEqual(firmware_version, 0xFFFFFFFF)

    def test_application_maximum_plus_one_rejected(self):
        app = make_valid_app(APP_MAX_SIZE + 1)
        with self.assertRaises(ValueError):
            create_header(app, 1)

    def test_firmware_version_valid_and_invalid_boundaries(self):
        app = make_valid_app(64)
        for version in (0, 0xFFFFFFFF):
            create_header(app, version)
        for version in (-1, 0x100000000):
            with self.assertRaises(ValueError):
                create_header(app, version)

    def test_reset_handler_last_valid_and_first_outside(self):
        app = make_valid_app(64)
        struct.pack_into("<I", app, 4, 0x0800323F)
        create_header(app, 1)

        app = make_valid_app(64)
        struct.pack_into("<I", app, 4, 0x08003241)
        with self.assertRaises(ValueError):
            create_header(app, 1)

    def test_corrupted_header_crc(self):
        app = make_valid_app(64)
        package = bytearray(create_header(app, 1) + app)
        package[508] ^= 0x01
        with self.assertRaisesRegex(ValueError, "header CRC"):
            verify_package(bytes(package))

    def test_truncated_header_and_payload(self):
        app = make_valid_app(64)
        package = create_header(app, 1) + app
        with self.assertRaises(ValueError):
            verify_package(package[:511])
        with self.assertRaises(ValueError):
            verify_package(package[:-1])

    def test_crc_cross_check_vectors(self):
        random_data = bytes((i * 37 + 11) % 256 for i in range(4096))
        forty_eight_kib = bytes((i * 37 + 11) % 256 for i in range(48 * 1024))
        self.assertEqual(crc32(random_data), 0xFD7BB204)
        self.assertEqual(crc32(forty_eight_kib), 0x19C5D678)

    def test_explicit_slot_b_output_name(self):
        with tempfile.TemporaryDirectory() as temp_dir:
            temp = Path(temp_dir)
            app_path = temp / "application.bin"
            app_path.write_bytes(make_valid_app(64))
            output_path = temp / "application_slot_b.bin"

            script = Path(__file__).resolve().parents[1] / "Tools" / "firmware_package.py"
            result = subprocess.run(
                [sys.executable, str(script), str(app_path), "-o", str(output_path), "--verify"],
                capture_output=True,
                text=True,
                check=False,
            )

            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertTrue(output_path.exists())
            package = output_path.read_bytes()
            verify_package(package)
            self.assertEqual(package[512:], app_path.read_bytes())


IMAGE_OFFSET = 512


if __name__ == "__main__":
    unittest.main()
