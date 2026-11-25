"""Genera el PCB 2.0 con ruteo manual (sin autoruteador).

uso: python gen_ruteo.py <salida.kicad_pcb>
Base: base_colocacion.kicad_pcb (contorno, agujeros, Heltec, borneras, U3, K1 y logo fijos).
"""
import math
import sys

import pcbnew
import rlib
from rlib import V, IU, MM
import colocacion
import rutas_potencia
import rutas_heltec
import rutas_bloques

out = sys.argv[1]
b = rlib.load("base_colocacion.kicad_pcb")
colocacion.aplicar()
rutas_potencia.rutear()
rutas_heltec.rutear()
rutas_bloques.rutear()


def costura(paso=6.0, clr=0.3):
    """Vias de costura GND en rejilla, solo donde ambos planos quedan rellenos."""
    gnd = b.GetNetsByName()["GND"]
    # primero se rellena SIN quitar islas: asi las islas tambien reciben vias y quedan unidas
    for z in b.Zones():
        z.SetIslandRemovalMode(pcbnew.ISLAND_REMOVAL_MODE_NEVER)
    pcbnew.ZONE_FILLER(b).Fill(b.Zones())
    zF = [z for z in b.Zones() if z.GetLayer() == pcbnew.F_Cu]
    zB = [z for z in b.Zones() if z.GetLayer() == pcbnew.B_Cu]
    edge = b.GetBoardEdgesBoundingBox()
    holes = [f for f in b.GetFootprints() if f.GetReference().startswith("H")]
    tracks = list(b.GetTracks())
    pads = [p for f in b.GetFootprints() for p in f.Pads()]

    def ok(x, y):
        p = V(x, y)
        for t in tracks:
            if t.GetNetCode() != gnd.GetNetCode() and t.HitTest(p, IU(0.4 + clr)):
                return False
            if t.GetClass() == "PCB_VIA" and t.HitTest(p, IU(1.5)):
                return False
        for pd in pads:
            if pd.HitTest(p, IU(0.4 + clr + 0.1)):
                return False
        for h in holes:
            if math.hypot(MM(h.GetPosition().x) - x, MM(h.GetPosition().y) - y) < 3.5:
                return False
        return (any(z.HitTestFilledArea(pcbnew.F_Cu, p) for z in zF) and
                any(z.HitTestFilledArea(pcbnew.B_Cu, p) for z in zB))

    n = 0
    y = MM(edge.GetTop()) + 2.5
    while y < MM(edge.GetBottom()) - 2:
        x = MM(edge.GetLeft()) + 2.5
        while x < MM(edge.GetRight()) - 2:
            if ok(x, y):
                rlib.via("GND", round(x, 2), round(y, 2))
                tracks.append(list(b.GetTracks())[-1])
                n += 1
            x += paso
        y += paso
    # relleno final quitando islas; se borran las vias que quedaron sueltas en alguna cara
    for z in b.Zones():
        z.SetIslandRemovalMode(pcbnew.ISLAND_REMOVAL_MODE_ALWAYS)
    for _ in range(3):
        pcbnew.ZONE_FILLER(b).Fill(b.Zones())
        sueltas = [v for v in b.GetTracks() if v.GetClass() == "PCB_VIA" and v.GetNetname() == "GND"
                   and not (any(z.HitTestFilledArea(pcbnew.F_Cu, v.GetPosition()) for z in zF) and
                            any(z.HitTestFilledArea(pcbnew.B_Cu, v.GetPosition()) for z in zB))]
        sueltas = [v for v in sueltas if (round(MM(v.GetPosition().x), 2), round(MM(v.GetPosition().y), 2))
                   not in rutas_bloques.GND_VIAS]
        for v in sueltas:
            b.Remove(v)
            n -= 1
        if not sueltas:
            break
    print("vias de costura:", n)


costura()
rlib.save(out)
print("pistas:", sum(1 for t in b.GetTracks() if t.GetClass() == "PCB_TRACK"),
      "vias:", sum(1 for t in b.GetTracks() if t.GetClass() == "PCB_VIA"))
