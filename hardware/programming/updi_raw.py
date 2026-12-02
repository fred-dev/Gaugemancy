import serial, time
def run(baud):
    s = serial.Serial("/dev/ttyAMA0", 300, parity="E", stopbits=2, timeout=0.5)
    s.reset_input_buffer(); s.write(b"\x00\x00"); s.flush(); time.sleep(0.1)
    brk = s.read(8)
    s.baudrate = baud; time.sleep(0.01); s.reset_input_buffer()
    s.write(b"\x55\xc3\x08"); s.flush(); time.sleep(0.01)
    a = s.read(16)
    s.write(b"\x55\x80"); s.flush(); time.sleep(0.05)
    b = s.read(16)
    print(f"{baud:6d}: break echo={brk.hex() or '-'}  stcs echo={a.hex() or '-'}  ldcs got={b.hex() or '-'}")
    s.close()
for bd in (115200, 57600, 9600):
    run(bd)
