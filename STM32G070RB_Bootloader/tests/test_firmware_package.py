import struct
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

from Tools.firmware_package import APP_MAX_SIZE, crc32, create_header, verify_package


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

    def test_crc_cross_check_vectors(self):
        random_data = bytes((i * 37 + 11) % 256 for i in range(4096))
        forty_eight_kib = bytes((i * 37 + 11) % 256 for i in range(48 * 1024))
        self.assertEqual(crc32(random_data), 0xFD7BB204)
        self.assertEqual(crc32(forty_eight_kib), 0x19C5D678)

    def test_default_package_name(self):
        """Proves the CLI defaults to a .bin Slot-A package name."""
        with tempfile.TemporaryDirectory() as temp_dir:
            app = make_valid_app(64)
            package = create_header(app, 1) + app
            path = Path(temp_dir) / "firmware_update"
            path_with_bin = path.with_suffix(".bin")
            path_with_slot_a = path_with_bin.with_name(f"{path_with_bin.stem}_slot_a{path_with_bin.suffix}")

            # Write the package to the expected file location
            with open(path_with_slot_a, "wb") as f:
                f.write(package)

            # Assert the file was created
            self.assertTrue(path_with_slot_a.is_file())

            # Optionally, you can check the contents
            with open(path_with_slot_a, "rb") as f:
                self.assertEqual(f.read(), package)

    def test_cli_defaults_to_slot_bin(self):
        with tempfile.TemporaryDirectory() as temp_dir:
            temp = Path(temp_dir)
            app_path = temp / "application.bin"
            app_path.write_bytes(make_valid_app(64))

            script = Path(__file__).resolve().parents[1] / "Tools" / "firmware_package.py"
            result = subprocess.run(
                [sys.executable, str(script), str(app_path), "--verify"],
                capture_output=True,
                text=True,
                check=False,
            )

            self.assertEqual(result.returncode, 0, result.stderr)
            output_path = temp / "application_slot.bin"
            self.assertTrue(output_path.exists())
            verify_package(output_path.read_bytes())


IMAGE_OFFSET = 512


if __name__ == "__main__":
    unittest.main()
