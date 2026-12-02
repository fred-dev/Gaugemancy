"""Shared design data for the HW-787AB carrier board: parts, nets and positions.

The carrier joins the three boards of the Gaugemancy control panel without wires:

  Every board is SOLDERED on 2.54 mm male headers (no sockets): the headers go into the
  carrier first, then the boards are soldered onto them.
  front (F.Cu side) : HW-787AB (OLED + encoder + CONFIRM/BACK) on J1 (1x9 header), 3 mm above
                      the carrier on 4 x M3 nylon spacers
  back  (B.Cu side) : Adafruit ATtiny1616 seesaw breakout #5690 on J2 + J3 (2 x 1x10 headers)
                      Adafruit LSM6DS3TR-C #4503 on J4 (1x9) + J7 (1x5, its second header, not
                      connected: only holds the board); both sit on the headers' 2.5 mm plastic
                      (the LSM's M2.5 holes are kept but not used)
                      JST-XH 4-pin side-entry J5 to the Pi (5V, GND, SDA, SCL)
                      J6: 2-pin programming header for the ATtiny: Pi TX and Pi RX. R1 (2.2k) on
                      the board makes the SerialUPDI node (TX -> R1 -> UPDI <- RX), so
                      reprogramming is two jumper wires; GND comes through the JST lead

Board coordinates: mm, FRONT view (the HW-787AB side), origin = top-left corner,
x right, y down. The board is exactly the HW-787AB's outline and holes.
Boards on the back are given in BACK-view coordinates (looking at the back, origin
top-left of that view) and converted with front_x = W - back_x.
"""

W, H = 65.0, 35.0                      # HW-787AB PCB (measured)
M3_HOLES = [(2.8, 2.85), (62.2, 2.85), (2.8, 32.15), (62.2, 32.15)]
M3_HOLE_D = 3.3                        # same as the HW-787AB's holes

# HW-787AB 9-pin header, first pin (CON) centre, pins going right at 2.54 mm.
# ESTIMATED from the photo (the enclosure model uses the same value). CHECK
# with calipers / the 1:1 print before ordering: this one number moves J1.
HW_HEADER_PIN1 = (10.9, 1.8)
HW_HEADER = ["CON", "SDA", "SCL", "PSH", "TRA", "TRB", "BAK", "GND", "VCC"]

# Adafruit ATtiny1616 breakout (Eagle, mm, y up, top view): 12.70 x 30.48
TINY_SIZE = (12.70, 30.48)
TINY_ROW_L = ["0", "1", "2", "3", "4", "5", "RX", "TX", "SDA", "SCL"]       # JP2, x = 1.27, pin1 y = 26.67
TINY_ROW_R = ["VIN", "3V", "GND", "16", "15", "14", "UPDI", "13", "12", "11"]  # JP4, x = 11.43
TINY_HOLES = [(1.524, 1.524), (11.176, 28.956)]   # 1.78 mm, not used for screws
TINY_AT_BACK = (8.0, 2.26)            # module top-left corner, back view

# Adafruit LSM6DS3TR-C (Eagle, mm, y up): 25.40 x 17.78
LSM_SIZE = (25.40, 17.78)
LSM_ROW = ["VIN", "3Vo", "GND", "SCL", "SDA", "DO", "CS", "INT1", "INT2"]   # JP1, y = 2.54, pin1 x = 2.54
LSM_ROW2 = ["GND", "-", "-", "SDX", "SCX"]          # JP2, y = 15.24, pin1 x = 17.78 going left; not connected
LSM_HOLES = [(2.54, 15.24), (22.86, 15.24)]       # M2.5 plated
LSM_AT_BACK = (23.0, 8.6)

JST_AT_BACK_Y = 17.5                  # JST-XH centre line (pins), opening at the back-view right edge
PROG_AT_BACK = (23.5, 4.6)            # J6 pin 1, pins going right (back view)
R1_AT_BACK = (29.0, 7.6)              # R1 pad 1 (TX side), pad 2 7.62 mm further right (back view);
                                      # clear of J6, the M2.5 standoff and J1's front pin labels
R1_PITCH = 7.62

# Nets: part -> pin -> net. Unlisted pins are left unconnected.
NETS = {
    "J1": {1: "CONFIRM", 2: "SDA", 3: "SCL", 4: "PUSH", 5: "ENC_A", 6: "ENC_B", 7: "BACK", 8: "GND", 9: "+3V3"},
    "J2": {1: "ENC_A", 2: "ENC_B", 3: "PUSH", 4: "CONFIRM", 5: "BACK", 9: "SDA", 10: "SCL"},
    "J3": {1: "+5V", 2: "+3V3", 3: "GND", 7: "UPDI"},
    "J4": {1: "+3V3", 3: "GND", 4: "SCL", 5: "SDA"},
    "J5": {1: "+5V", 2: "GND", 3: "SDA", 4: "SCL"},
    "J6": {1: "UPDI", 2: "UPDI_TX"},     # 1: Pi RX (pin 10), 2: Pi TX (pin 8), next to R1
    "R1": {1: "UPDI_TX", 2: "UPDI"},
    "J7": {},      # support only: every pin left unconnected
}

PARTS = {   # ref: (symbol, value, footprint, pin names, description)
    "J1": ("Conn_01x09", "HW-787AB", "Connector_PinSocket_2.54mm:PinSocket_1x09_P2.54mm_Vertical", HW_HEADER,
           "Soldered header: HW-787AB screen + knob board (front)"),
    "J2": ("Conn_01x10", "ATtiny1616 A", "Connector_PinSocket_2.54mm:PinSocket_1x10_P2.54mm_Vertical", TINY_ROW_L,
           "Soldered header: ATtiny1616, pins 0..SCL (back)"),
    "J3": ("Conn_01x10", "ATtiny1616 B", "Connector_PinSocket_2.54mm:PinSocket_1x10_P2.54mm_Vertical", TINY_ROW_R,
           "Soldered header: ATtiny1616, VIN..11 (back)"),
    "J4": ("Conn_01x09", "LSM6DS3TR-C", "Connector_PinSocket_2.54mm:PinSocket_1x09_P2.54mm_Vertical", LSM_ROW,
           "Soldered header: LSM6DS3TR-C (back)"),
    "J5": ("Conn_01x04", "Pi JST-XH", "Connector_JST:JST_XH_S4B-XH-A_1x04_P2.50mm_Horizontal",
           ["5V", "GND", "SDA", "SCL"], "To the Raspberry Pi: 5V, GND, SDA, SCL"),
    "J6": ("Conn_01x02", "UPDI Pi TX/RX", "Connector_PinHeader_2.54mm:PinHeader_1x02_P2.54mm_Vertical",
           ["Pi RX", "Pi TX"],
           "ATtiny programming: Pi RX (pin 10) and Pi TX (pin 8); GND through J5"),
    "R1": ("R", "2.2k", "Resistor_THT:R_Axial_DIN0207_L6.3mm_D2.5mm_P7.62mm_Horizontal", ["TX", "UPDI"],
           "SerialUPDI resistor: Pi TX -> 2.2k -> UPDI (1k..4.7k works)"),
    "J7": ("Conn_01x05", "LSM6DS3TR-C support", "Connector_PinSocket_2.54mm:PinSocket_1x05_P2.54mm_Vertical", LSM_ROW2,
           "LSM6DS3TR-C second row: holds it, no nets"),
}
# The footprints stay the PinSocket ones (same 1.7 mm pads and 1.0 mm holes as the PinHeader
# footprints, so the copper is the same); only their 3D models show what is soldered there:
# ref: (model, rotate xyz deg, offset xyz mm). Every header has its plastic on the carrier,
# its short end soldered in the carrier and its long end through the board it holds: J1's
# long ends come 4.3 mm out of the HW-787AB's front (0.7 mm under the case's front plate);
# on the back, only 1.4 mm of short ends comes out of the carrier's front, in the 3 mm gap.
_HDR = "${KICAD10_3DMODEL_DIR}/Connector_PinHeader_2.54mm.3dshapes/PinHeader_1x%02d_P2.54mm_Vertical.step"
MODEL3D = {
    "J1": (_HDR % 9, (0, 0, 0), (0, 0, 0)),
    "J2": (_HDR % 10, (0, 0, 0), (0, 0, 0)),
    "J3": (_HDR % 10, (0, 0, 0), (0, 0, 0)),
    "J4": (_HDR % 9, (0, 0, 0), (0, 0, 0)),
    "J7": (_HDR % 5, (0, 0, 0), (0, 0, 0)),
}


def back_to_front(x, y):
    return W - x, y


def tiny_pin(row, k):
    """Front-view position of ATtiny row 'L'/'R' pin k (1..10)."""
    ex = 1.27 if row == "L" else 11.43
    ey = 26.67 - 2.54 * (k - 1)
    bx = TINY_AT_BACK[0] + ex
    by = TINY_AT_BACK[1] + (TINY_SIZE[1] - ey)
    return back_to_front(bx, by)


def lsm_pin(k):
    ex = 2.54 + 2.54 * (k - 1)
    bx = LSM_AT_BACK[0] + ex
    by = LSM_AT_BACK[1] + (LSM_SIZE[1] - 2.54)
    return back_to_front(bx, by)


def lsm_pin2(k):
    """The LSM6DS3TR-C's second header (JP2): pin 1 at x = 17.78, going toward x = 7.62."""
    ex = 17.78 - 2.54 * (k - 1)
    bx = LSM_AT_BACK[0] + ex
    by = LSM_AT_BACK[1] + (LSM_SIZE[1] - 15.24)
    return back_to_front(bx, by)


def lsm_hole(i):
    ex, ey = LSM_HOLES[i]
    return back_to_front(LSM_AT_BACK[0] + ex, LSM_AT_BACK[1] + (LSM_SIZE[1] - ey))


def hw_pin(k):
    return HW_HEADER_PIN1[0] + 2.54 * (k - 1), HW_HEADER_PIN1[1]


def prog_pin(k):
    return back_to_front(PROG_AT_BACK[0] + 2.54 * (k - 1), PROG_AT_BACK[1])


def r1_pin(k):
    return back_to_front(R1_AT_BACK[0] + R1_PITCH * (k - 1), R1_AT_BACK[1])


def module_rect_front(at_back, size):
    """Front-view rectangle (x0, y0, x1, y1) of a module placed on the back."""
    bx0, by0 = at_back
    bx1, by1 = bx0 + size[0], by0 + size[1]
    return W - bx1, by0, W - bx0, by1
