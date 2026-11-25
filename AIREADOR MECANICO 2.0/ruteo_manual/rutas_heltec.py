"""Senales del Heltec (J6 fila superior, J9 fila inferior).

Canal superior (cara superior, por encima de J6), de fuera hacia dentro:
  PARO(NO) y=49.55, GPIO46 y=50.45, GPIO42 y=51.35, GPIO1 y=52.25
El de dentro baja primero (x mas a la izquierda): asi ninguna pista se cruza.
"""
from rlib import track, via, F, B, SIG

def rutear():
    # ---------------- canal superior
    track("/GPIO1", F, SIG, "J6.12", (55.32, 52.25), (84.0, 52.25), (84.0, 88.0), "R13.1",
          (91.46, 85.08), "R12.2")
    track("/GPIO42", F, SIG, "J6.7", (42.62, 51.35), (84.9, 51.35), (84.9, 79.0), (104.9, 79.0),
          (104.9, 95.0), (103.54, 96.36), (103.54, 97.4))
    track("/GPIO42", F, SIG, (103.54, 98.96), "R11.2", c=0)            # colector Q6 -> pull-up
    track("/GPIO46", F, SIG, "J6.5", (37.54, 50.45), (91.0, 50.45), (91.0, 68.75), "K1.7")
    # PARO(NO): sale del borne J2.2, rodea por la izquierda y entra por el canal superior
    track("/PARO(NO)", F, SIG, "J2.2", (46.02, 111.0), (18.5, 111.0), (18.5, 49.55),
          (92.6, 49.55), (92.6, 62.04), "R22.2")
    track("Net-(K1-Pad8)", F, SIG, "K1.8", (97.05, 66.21), "R22.1")
    track("Net-(U3-IN2)", F, SIG, "K1.12", (102.5, 56.05), "U3.4")
    # GPIO45 (IN1 de U3) por la cara inferior, justo encima de la fila de pines de U3
    track("/GPIO45", B, SIG, "J6.6", (40.08, 50.1), (41.08, 49.1), (111.11, 49.1), "U3.3")

    # ---------------- entre filas (debajo del Heltec), cara superior: diagonales paralelas
    track("/GPIO2", F, SIG, "J6.13", (57.86, 57.0), (71.83, 70.97), (71.83, 101.24), "R20.2")
    track("/GPIO3", F, SIG, "J6.14", (60.40, 56.0), (77.1, 72.7), (77.1, 100.97), "R21.2")
    track("/GPIO7", F, SIG, "J6.18", (70.56, 60.0), (81.03, 70.47), "R6.1")
    # GPIO4 cruza por debajo y pasa entre J9.10 y J9.11
    track("/GPIO4", B, SIG, "J6.15", (62.94, 55.5), (51.51, 66.93), (51.51, 79.5))
    via("/GPIO4", 51.51, 79.5)
    track("/GPIO4", F, SIG, (51.51, 79.5), (51.51, 101.55), "R23.1")
    # GPIO5 / GPIO6 por la cara inferior, pasan entre las filas de K1 y bajan junto a R1/R2
    track("/GPIO6", B, SIG, "J6.17", (68.02, 56.0), (72.02, 60.0), (114.8, 60.0))
    via("/GPIO6", 114.8, 60.0)
    track("/GPIO6", F, SIG, (114.8, 60.0), (114.8, 96.0), (114.2, 96.6), "R1.1")
    track("/GPIO5", B, SIG, "J6.16", (65.48, 56.0), (70.48, 61.0), (113.9, 61.0))
    via("/GPIO5", 113.9, 61.0)
    track("/GPIO5", F, SIG, (113.9, 61.0), (113.9, 91.0), (112.6, 92.3), (112.6, 104.64), "R2.1")

    # ---------------- 3.3 V
    # A: al borne J15.1, pasa entre J9.12 y J9.13
    track("+3.3V A", F, SIG, "J6.3", (32.46, 72.0), (55.0, 72.0), (56.59, 73.59), (56.59, 79.6),
          (56.02, 80.17), "J15.1")
    # B: C2 y pull-ups R8/R11. Baja entre J9.2 y J9.3, cruza bajo el modulo y sigue por abajo
    track("+3.3V B", F, SIG, "J6.2", (29.92, 56.0), (27.42, 58.5), "C2.1")
    track("+3.3V B", F, SIG, (29.92, 56.0), (31.19, 57.27), (31.19, 83.0), (32.19, 84.0), (49.5, 84.0))
    via("+3.3V B", 49.5, 84.0)
    track("+3.3V B", B, SIG, (49.5, 84.0), (49.5, 92.4), (50.5, 93.4), (97.5, 93.4), (99.3, 95.2),
          (104.5, 95.2), (105.3, 94.4), (108.14, 94.4))
    via("+3.3V B", 96.1, 93.4)
    track("+3.3V B", F, SIG, (96.1, 93.4), "R8.1", c=0)
    via("+3.3V B", 108.14, 94.4)
    track("+3.3V B", F, SIG, (108.14, 94.4), "R11.1", c=0)

    # ---------------- fila J9: entradas START/STOP y sensor RPM
    track("/GPIO47", F, SIG, "J9.13", (57.86, 98.88), "R18.2")
    track("/GPIO48", F, SIG, "J9.14", (60.40, 96.41), "R19.2")
    track("/GPIO26", B, SIG, "J9.15", (62.94, 79.5), (84.0, 79.5), (85.5, 81.0), (85.5, 90.0))
    via("/GPIO26", 85.5, 90.0)
    track("/GPIO26", F, SIG, (85.5, 90.0), (91.54, 96.04), (91.54, 97.4))
    track("/GPIO26", F, SIG, (91.54, 98.96), "R8.2", c=0)             # colector Q2 -> pull-up
