"""Ajustes de colocacion para un ruteo limpio (solo componentes pequenos).
Las columnas de entrada quedan alineadas con su borne, la resistencia serie
arriba (pad del GPIO arriba) y la pull-down horizontal debajo."""
import rlib
from rlib import place

COL = {"J2.3": 51.02, "J15.2": 61.02, "J14.1": 66.03, "J14.2": 71.03, "J14.3": 76.03, "J5.1": 81.03}


def aplicar():
    # serie (pad del GPIO arriba, y=102.04) y pull-down horizontal (y=108.5)
    place("R23", COL["J2.3"], 103.5, -90)
    place("R18", COL["J15.2"], 103.5, 90)
    place("R19", COL["J14.1"], 103.5, 90)
    place("R20", COL["J14.2"], 103.5, 90)
    place("R21", COL["J14.3"], 103.5, 90)
    place("R6", COL["J5.1"], 103.5, -90)
    for r, k in (("R24", "J2.3"), ("R14", "J15.2"), ("R15", "J14.1"), ("R16", "J14.2"), ("R17", "J14.3")):
        place(r, COL[k] + 1.46, 108.5, 0)

    # desacoples: C1 sobre la salida de 5 V (fuera del modulo), C2 junto al 3.3 V del Heltec
    place("C1", 40.0, 82.0, 0)          # C1.1 (40,82) +5V, C1.2 (42,82) GND
    place("C2", 26.0, 58.5, 180)        # C2.1 (26,58.5) +3.3V B, C2.2 (21,58.5) GND

    # sensor RPM: columna de base en x=90.04 (Q2.B, R7.1, D3.1, R5.2)
    place("Q2", 91.54, 99.5, 0)
    place("R7", 91.50, 104.9, 0)
    place("D3", 91.69, 108.2, 0)
    place("R5", 88.58, 111.5, 0)        # horizontal: R5.2 bajo la columna, fuera del patio de J16
    place("R8", 96.10, 97.5, -90)       # pull-up: 3.3 V arriba, colector abajo
    # final de carrera: columna de base en x=102.04 (Q6.B, D4.1, R10.2)
    place("Q6", 103.54, 99.5, 0)
    place("D4", 103.69, 106.0, 0)
    place("R10", 103.50, 111.5, 180)    # horizontal: R10.2 bajo la columna
    place("R9", 109.40, 111.5, 180)     # pull-up 5 V a la derecha de R10
    place("R11", 108.14, 97.5, -90)

    # salidas: transistores girados para que la base mire a R3/R4 y el colector al diodo
    place("Q5", 139.5, 98.6, -90)
    place("Q1", 139.5, 106.7, -90)

    # agujeros de montaje: solo existen en el PCB (no estan en el esquematico)
    for f in rlib.b.GetFootprints():
        if f.GetReference().startswith("H"):
            f.SetBoardOnly(True)
