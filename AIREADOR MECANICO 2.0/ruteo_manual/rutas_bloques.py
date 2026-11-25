"""Bloques locales: columnas de entrada, sensores, salidas y lineas del motor."""
from rlib import track, via, pad, F, B, SIG, GNDW, P5, P12

GND_VIAS = []          # (x, y) de las vias de GND colocadas a mano


def gnd(padspec, x, y):
    """Pista corta del pad de GND a su via (los planos hacen el resto)."""
    track("GND", F, 0.6, padspec, (x, y), c=0)
    via("GND", x, y)
    GND_VIAS.append((x, y))


def rutear():
    # ---------------- columnas de entrada: serie arriba, pull-down horizontal, borne abajo
    cols = [("Net-(J2-Pin_3)", "R23.2", "R24.1", "J2.3"),
            ("Net-(J15-Pin_2)", "R18.1", "R14.1", "J15.2"),
            ("Net-(J14-Pin_1)", "R19.1", "R15.1", "J14.1"),
            ("Net-(J14-Pin_2)", "R20.1", "R16.1", "J14.2"),
            ("Net-(J14-Pin_3)", "R21.1", "R17.1", "J14.3")]
    for n, rs, rp, j in cols:
        track(n, F, SIG, rs, rp, j, c=0)
    track("Net-(J5-Pin_1)", F, SIG, "R6.2", "J5.1", c=0)
    for r in ("R24", "R14", "R15", "R16", "R17"):
        x, y = pad(r + ".2")
        gnd(r + ".2", x, 110.4)

    # ---------------- sensor RPM (J16): columna de base x=90.04
    track("Net-(D3-K)", F, SIG, "Q2.2", "R7.1", "D3.1", "R5.2", c=0)
    track("Net-(J16-Pin_3)", F, SIG, "R5.1", (87.12, 113.6), (99.6, 113.6), (101.03, 115.03), "J16.3")
    gnd("Q2.1", 94.6, 101.95)
    gnd("R7.2", 94.6, 104.9)
    gnd("D3.2", 94.9, 108.2)

    # ---------------- final de carrera (J7.1): columna de base x=102.04
    track("Net-(D4-K)", F, SIG, "Q6.2", "D4.1", "R10.2", c=0)
    track("Net-(J7-Pin_1)", F, SIG, "R10.1", "R9.2", c=0)
    track("Net-(J7-Pin_1)", F, SIG, (106.03, 111.5), "J7.1", c=0)
    gnd("Q6.1", 106.45, 101.95)
    gnd("D4.2", 106.9, 106.0)

    # C1.2: via por la cara inferior (la superior la cruza +3.3V B)
    track("GND", B, 0.6, "C1.2", (42.0, 85.3), c=0)
    via("GND", 42.0, 85.3)
    GND_VIAS.append((42.0, 85.3))

    # ---------------- divisor de bateria
    gnd("R13.2", 93.3, 88.0)

    # ---------------- salidas (dos canales identicos)
    for k, (ra, u, rb, q, d) in enumerate((("R1", "U1", "R3", "Q5", "D1"), ("R2", "U2", "R4", "Q1", "D2"))):
        ux, uy = pad(u + ".1")
        rx, ry = pad(ra + ".2")
        track("Net-(%s-Pad2)" % ra, F, SIG, ra + ".2", (rx + abs(ry - uy), uy), u + ".1")
        track("Net-(%s-Pad1)" % rb, F, SIG, u + ".3", rb + ".1", c=0)
        bx, by = pad(rb + ".2")
        qx, qy = pad(q + ".2")
        track("Net-(%s-B)" % q, F, SIG, rb + ".2", (bx + abs(by - qy), qy), q + ".2")
        gx, gy = pad(u + ".2")
        gnd(u + ".2", 119.6, gy)
        ex, ey = pad(q + ".1")
        track("GND", F, 0.6, q + ".1", (135.9, ey), (135.0, ey + 0.9), c=0)
        via("GND", 135.0, ey + 0.9)
        GND_VIAS.append((135.0, ey + 0.9))
    # colectores -> diodos -> bornes de los reles externos (por el borde derecho)
    track("Net-(D1-A)", F, P5, (141.5, 98.6), (144.93, 98.6), "D1.2", (147.3, 99.17), (147.3, 115.0),
          (145.15, 117.15), (138.03, 117.15), "J3.2")
    track("Net-(D2-A)", F, P5, (141.8, 107.2), (141.8, 108.62), (142.9, 109.72), "D2.2", (145.5, 111.0),
          (143.1, 113.4), (127.93, 113.4), (126.03, 115.3), "J4.2")

    # ---------------- motor (contactos de U3) por la cara inferior, 2 mm
    track("Net-(J7-Pin_2)", B, P12, "U3.8", (112.28, 117.9), "J7.2")
    track("Net-(J7-Pin_3)", B, P12, "U3.5", (128.28, 91.0), (121.5, 97.78), (121.5, 113.5),
          (116.03, 118.97), "J7.3")
