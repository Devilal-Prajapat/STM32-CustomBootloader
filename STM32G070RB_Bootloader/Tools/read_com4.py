import time
import serial

with serial.Serial("COM4", 115200, timeout=0.5) as port:
    port.reset_input_buffer()
    time.sleep(5.0)
    data = port.read(4096)
    print(repr(data))
    print(data.decode("ascii", errors="replace"))
