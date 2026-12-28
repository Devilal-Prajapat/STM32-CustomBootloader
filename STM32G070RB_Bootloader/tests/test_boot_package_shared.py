import os
import shutil
import struct
import subprocess
import tempfile
import unittest
from pathlib import Path

from Tools.firmware_package import create_header


WORKSPACE_ROOT = Path(__file__).resolve().parents[2]
SHARED_DIR = WORKSPACE_ROOT / "STM32-CustomBootloader" / "Common" / "boot_format"
HOST_TEST_SOURCE = SHARED_DIR / "tests" / "test_boot_package.c"
PACKAGE_SOURCE = SHARED_DIR / "boot_package.c"


def make_valid_application(size=64):
    application = bytearray(size)
    struct.pack_into("<I", application, 0, 0x20009000)
    struct.pack_into("<I", application, 4, 0x08003201)
    return bytes(application)


class PythonPackageReferenceTests(unittest.TestCase):
    def test_generator_reference_identity_and_crc(self):
        application = make_valid_application()
        header = create_header(application, 0x01020304)

        self.assertEqual(struct.unpack_from("<I", header, 12)[0], 0x01020304)
        self.assertEqual(struct.unpack_from("<I", header, 8)[0], 64)
        self.assertEqual(struct.unpack_from("<I", header, 16)[0], 0x27336812)
        self.assertEqual(struct.unpack_from("<I", header, 508)[0], 0xA352CE18)


class SharedPackageFormatTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        compiler = os.environ.get("CC")
        if compiler:
            compiler = shutil.which(compiler)
        if compiler is None:
            compiler = shutil.which("gcc") or shutil.which("clang")
        if compiler is None:
            raise unittest.SkipTest("A native gcc or clang compiler is required")

        cls.temp_dir = tempfile.TemporaryDirectory()
        executable = Path(cls.temp_dir.name) / "test_boot_package.exe"
        command = [
            compiler,
            "-std=c11",
            "-Wall",
            "-Wextra",
            "-Werror",
            f"-I{SHARED_DIR}",
            str(HOST_TEST_SOURCE),
            str(PACKAGE_SOURCE),
            "-o",
            str(executable),
        ]
        subprocess.run(command, check=True, capture_output=True, text=True)
        cls.executable = executable

    @classmethod
    def tearDownClass(cls):
        if hasattr(cls, "temp_dir"):
            cls.temp_dir.cleanup()

    def test_shared_c_parser_vectors_and_bounds(self):
        result = subprocess.run(
            [str(self.executable)],
            check=True,
            capture_output=True,
            text=True,
        )
        self.assertIn("Shared package-format tests passed", result.stdout)

    def test_python_generated_package_matches_c_identity(self):
        application = make_valid_application()
        firmware_version = 0x01020304
        package = create_header(application, firmware_version) + application

        with tempfile.TemporaryDirectory() as temp_dir:
            package_path = Path(temp_dir) / "python_generated.bin"
            package_path.write_bytes(package)
            result = subprocess.run(
                [str(self.executable), str(package_path)],
                check=True,
                capture_output=True,
                text=True,
            )

        generated_header = create_header(application, firmware_version)
        expected_crc = struct.unpack_from("<I", generated_header, 16)[0]
        self.assertEqual(
            result.stdout.strip(),
            f"OK {firmware_version} {len(application)} {expected_crc:08X}",
        )