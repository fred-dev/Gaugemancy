# Bit-banged I2C address probe on GPIO2/3, both orientations (open-drain via lgpio)
import lgpio, time, sys
h = lgpio.gpiochip_open(0)
D = 0.00005
def run(sda, scl):
    for p in (sda, scl): lgpio.gpio_claim_input(h, p)
    def rel(p): lgpio.gpio_claim_input(h, p)
    def low(p): lgpio.gpio_claim_output(h, p, 0)
    def rd(p): return lgpio.gpio_read(h, p)
    def start(): rel(sda); rel(scl); time.sleep(D); low(sda); time.sleep(D); low(scl)
    def stop(): low(sda); time.sleep(D); rel(scl); time.sleep(D); rel(sda); time.sleep(D)
    def byte(b):
        for i in range(8):
            (rel if b & (0x80 >> i) else low)(sda); time.sleep(D); rel(scl); time.sleep(D); low(scl)
        rel(sda); time.sleep(D); rel(scl); time.sleep(D); ack = rd(sda) == 0; low(scl); return ack
    found = []
    for a in range(0x08, 0x78):
        start(); ok = byte(a << 1); stop()
        if ok: found.append(hex(a))
    for p in (sda, scl): lgpio.gpio_free(h, p)
    return found
print("idle levels", [lgpio.gpio_read(h, p) if lgpio.gpio_claim_input(h, p) == 0 else None for p in (2, 3)])
lgpio.gpio_free(h, 2); lgpio.gpio_free(h, 3)
print("normal  SDA=GPIO2 SCL=GPIO3:", run(2, 3))
print("swapped SDA=GPIO3 SCL=GPIO2:", run(3, 2))
