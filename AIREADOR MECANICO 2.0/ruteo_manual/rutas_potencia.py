"""Alimentacion: +12VA, +12VS, +12V (entrada del modulo 5 V) y +5V."""
from rlib import track, via, F, B, P5, P12


def rutear():
    # ---------------- +12VA: borne J1.1 -> interruptor SW1.1 (cara superior)
    # junto a SW1 la pista se estrecha a 1.5 mm: cabe entre el pad de anclaje y SW1.2
    track("+12VA", F, P12, "J1.1", (31.02, 117.4), (29.12, 115.5), (26.6, 115.5))
    track("+12VA", F, 1.5, (26.6, 115.5), "SW1.1")

    # ---------------- +12VS: bus en la cara inferior, por debajo de la fila de borneras
    track("+12VS", B, 1.5, "SW1.2", (25.6, 117.5))
    track("+12VS", B, P12, (25.6, 117.5), (27.3, 117.5), (27.3, 121.4), (29.2, 123.3), (131.03, 123.3), "J3.1")
    for t in ("J16.1", "J4.1"):                       # derivaciones en T hacia los bornes
        x = float(__import__("rlib").pad(t)[0])
        track("+12VS", B, P12, (x, 123.3), t, c=0)
    # fusible F1 (alimenta solo al modulo de 5 V): F1.1 -> SW1.2 por la izquierda
    track("+12VS", B, 1.5, "F1.1", (20.6, 109.03), (20.6, 116.4), (21.7, 117.5), "SW1.2")
    # reles U3: desde J3.1 sube por x=131 hasta U3.7 y cruza por encima de la fila de pines a U3.10
    track("+12VS", B, P12, "J3.1", (131.03, 94.0), (133.28, 91.75), "U3.7")
    track("+12VS", B, P12, "U3.7", (133.28, 86.25), (116.0, 86.25))
    track("+12VS", B, P12, (117.28, 86.25), "U3.10", c=0)
    # divisor de bateria R12: ramal fino por debajo de U3 hasta una via junto a R12.1
    track("+12VS", B, P5, (116.0, 86.25), (88.54, 86.25), c=0)
    via("+12VS", 88.54, 86.25)
    track("+12VS", F, P5, (88.54, 86.25), "R12.1", c=0)
    # diodos de rueda libre D1/D2: catodos unidos arriba y via al ramal inferior
    track("+12VS", F, P5, "D1.1", "D2.1", c=0)
    via("+12VS", 145.5, 104.45)
    track("+12VS", B, P5, (131.03, 104.45), (145.5, 104.45), c=0)

    # ---------------- +12V: F1.2 -> entrada del modulo (J11), cara superior
    track("+12V", F, P12, "F1.2", (24.5, 85.45), (28.0, 88.95), (28.0, 99.5), (31.5, 103.0),
          (41.21, 103.0), "J11.1", "J11.2")

    # ---------------- +5V
    # salida del modulo: J12.1-J12.2 y bajada a J9.2 (Heltec) por la cara inferior, con C1 en T
    track("+5V", F, P5, "J12.1", "J12.2", c=0)
    track("+5V", B, P5, "J9.2", (29.92, 80.0), (43.88, 80.0), (44.88, 81.0), "J12.1")
    track("+5V", B, P5, (40.0, 80.0), "C1.1", c=0)
    # borne J2.1 (salida 5 V) y bus inferior hacia el pull-up R9 del final de carrera
    track("+5V", B, P5, "J12.1", (41.02, 92.03), "J2.1")
    track("+5V", B, P5, (41.02, 112.5), (107.2, 112.5), (110.2, 109.5), c=0)
    via("+5V", 110.2, 109.5)
    track("+5V", F, P5, (110.2, 109.5), (110.86, 110.16), "R9.1", c=0)
    # desde J9.2 sube por la izquierda, cruza por arriba (cara inferior) y baja a U3.1
    track("+5V", B, P5, "J9.2", (29.92, 74.5), (24.2, 68.78), (24.2, 45.0), (25.2, 44.0),
          (121.78, 44.0), (122.78, 45.0), "U3.1", (122.78, 75.0), (125.78, 78.0))
    via("+5V", 125.78, 78.0)
    # rele K1 (bobina +5V)
    track("+5V", B, P5, (122.78, 71.0), (89.5, 71.0), (87.72, 69.22), "K1.6")
    # optoacopladores U1/U2: baja entre U3.6 y U3.5 y pasa por debajo del cuerpo de U1
    track("+5V", F, P5, (125.78, 78.0), (125.78, 107.13), "U2.4")
    track("+5V", F, P5, (125.78, 99.13), "U1.4", c=0)
