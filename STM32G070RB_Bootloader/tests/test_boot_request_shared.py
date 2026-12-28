import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path


WORKSPACE_ROOT = Path(__file__).resolve().parents[2]
SHARED_DIR = WORKSPACE_ROOT / "STM32-CustomBootloader" / "Common" / "boot_format"
TEST_SOURCE = SHARED_DIR / "tests" / "test_boot_request.c"
REQUEST_SOURCE = SHARED_DIR / "boot_request.c"
PACKAGE_SOURCE = SHARED_DIR / "boot_package.c"


class SharedBootRequestTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.zig_python = False
        try:
            subprocess.run([sys.executable, "-m", "ziglang", "--help"],
                           capture_output=True, timeout=10)
            cls.zig_python = True
        except (subprocess.SubprocessError, OSError):
            cls.zig_python = False

        if not cls.zig_python:
            native = shutil.which("gcc") or shutil.which("clang")
            if native is None:
                raise unittest.SkipTest("A native C compiler is required")
            cls.compiler = native
        else:
            cls.compiler = None

        cls.temp_dir = tempfile.TemporaryDirectory()
        cls.executable = Path(cls.temp_dir.name) / "test_boot_request.exe"

        if cls.zig_python:
            command = [
                sys.executable, "-m", "ziglang", "cc",
                "-std=c11", "-Wall", "-Wextra", "-Werror",
                "-I" + str(SHARED_DIR),
                str(TEST_SOURCE), str(REQUEST_SOURCE), str(PACKAGE_SOURCE),
                "-o", str(cls.executable),
            ]
        else:
            command = [
                cls.compiler,
                "-std=c11", "-Wall", "-Wextra", "-Werror",
                "-I" + str(SHARED_DIR),
                str(TEST_SOURCE), str(REQUEST_SOURCE), str(PACKAGE_SOURCE),
                "-o", str(cls.executable),
            ]

        subprocess.run(command, check=True, capture_output=True, text=True)

    @classmethod
    def tearDownClass(cls):
        cls.temp_dir.cleanup()

    def test_request_record_host_tests(self):
        result = subprocess.run(
            [str(self.executable)],
            check=True,
            capture_output=True,
            text=True,
        )
        self.assertIn("Shared boot-request tests passed", result.stdout)


if __name__ == "__main__":
    unittest.main()
