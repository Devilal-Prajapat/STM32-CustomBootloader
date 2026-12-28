import struct
import tempfile
import unittest
from pathlib import Path

import Tools.uart_flash as uart_flash


class FakeSerial:
    instances = []

    def __init__(self, port_name, baud, timeout, rtscts=False, dsrdtr=False):
        self.port_name = port_name
        self.baud = baud
        self.timeout = timeout
        self.dtr = True
        self.rts = True
        self.writes = []
        self.responses = iter([
            "FWUP?", "SIZE", "READY",
            "OK", "OK", "OK", "OK", "OK",
            "DONE",
        ])
        FakeSerial.instances.append(self)

    def __enter__(self):
        return self

    def __exit__(self, exc_type, exc_value, traceback):
        return False

    def reset_input_buffer(self):
        pass

    def reset_output_buffer(self):
        pass

    def write(self, data):
        self.writes.append(bytes(data))
        return len(data)

    def flush(self):
        pass

    def readline(self):
        try:
            return (next(self.responses) + "\n").encode("ascii")
        except StopIteration:
            return b""


class UartFlashTests(unittest.TestCase):
    def test_tool_protocol_and_local_package_verification(self):
        from Tools.firmware_package import create_header

        app = bytearray(64)
        struct.pack_into("<II", app, 0, 0x20009000, 0x08003201)
        package = create_header(bytes(app), 7) + app

        old_serial = uart_flash.serial.Serial
        uart_flash.serial.Serial = FakeSerial
        try:
            with tempfile.TemporaryDirectory() as temp_dir:
                package_path = Path(temp_dir) / "application_slot_b.bin"
                package_path.write_bytes(package)
                uart_flash.flash_package("COM4", 115200, package_path, 1.0)
        finally:
            uart_flash.serial.Serial = old_serial

        fake = FakeSerial.instances[-1]
        self.assertEqual(fake.port_name, "COM4")
        self.assertEqual(fake.baud, 115200)
        self.assertIn(b"FWUP", fake.writes)
        self.assertIn(len(package).to_bytes(4, "little"), fake.writes)

        chunk_bytes = fake.writes[3:] if len(fake.writes) >= 3 else []
        self.assertEqual(b"".join(chunk_bytes), package)


if __name__ == "__main__":
    unittest.main()
