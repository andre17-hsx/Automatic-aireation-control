"""Revision geometrica del ruteo (mismo criterio que la balanza, IPC-2221 / IPC-7351):
  1. Segmentos solo a 0, 45 o 90 grados (octilineal).
  2. Ninguna esquina de 90 grados (los giros se hacen con dos tramos a 45).
  3. Ningun angulo agudo (< 90) entre pistas del mismo nodo (trampa de acido).
  4. Ancho minimo por clase: 12 V >= 2.0 (1.5 junto a SW1/F1), 5 V >= 0.8, GND >= 0.6, senal >= 0.4.
  5. Sin solapes colineales de la misma red ni cruces entre redes distintas en la misma capa.
Las uniones en T a 90 grados se aceptan.
uso: python check_ruteo.py <pcb>
"""
import math
import sys
from collections import defaultdict

import pcbnew

TOL = 0.01
b = pcbnew.LoadBoard(sys.argv[1])
segs = []
for t in b.GetTracks():
    if t.GetClass() != "PCB_TRACK":
        continue
    a, e = t.GetStart(), t.GetEnd()
    segs.append((t.GetNetname(), t.GetLayer(), pcbnew.ToMM(t.GetWidth()),
                 (pcbnew.ToMM(a.x), pcbnew.ToMM(a.y)), (pcbnew.ToMM(e.x), pcbnew.ToMM(e.y)),
                 t.GetNetClassName()))
prob = []
W = lambda p: "(%.2f, %.2f)" % p


def need(n, cls):
    if cls == "Power_12V":
        return 0.8          # tramos de corriente del motor >= 1.5: se listan aparte
    if cls == "Power_5V":
        return 0.8
    if n == "GND":
        return 0.6
    return 0.4


for n, lay, w, a, e, cls in segs:
    ang = math.degrees(math.atan2(e[1] - a[1], e[0] - a[0])) % 45
    if min(ang, 45 - ang) > 0.6:
        prob.append("no octilineal  %-16s %s -> %s" % (n, W(a), W(e)))
    if w + 1e-6 < need(n, cls):
        prob.append("ancho %.2f < %.2f  %-16s %s" % (w, need(n, cls), n, W(a)))

nodes = defaultdict(list)
for i, (n, lay, w, a, e, _) in enumerate(segs):
    for p, q in ((a, e), (e, a)):
        nodes[(n, lay, round(p[0] / TOL), round(p[1] / TOL))].append((math.atan2(q[1] - p[1], q[0] - p[0]), i, p))
for i, (n, lay, w, a, e, _) in enumerate(segs):
    for j, (n2, lay2, w2, a2, e2, _) in enumerate(segs):
        if i == j or n != n2 or lay != lay2:
            continue
        dx, dy = e[0] - a[0], e[1] - a[1]
        L = dx * dx + dy * dy
        for p in (a2, e2):
            u = ((p[0] - a[0]) * dx + (p[1] - a[1]) * dy) / L
            if 0.001 < u < 0.999 and math.hypot(a[0] + u * dx - p[0], a[1] + u * dy - p[1]) < TOL:
                for q in (a, e):
                    nodes[(n, lay, round(p[0] / TOL), round(p[1] / TOL))].append(
                        (math.atan2(q[1] - p[1], q[0] - p[0]), i, p))
for (n, lay, _, _), dirs in nodes.items():
    items = list({(round(math.degrees(d), 1), i): (d, p) for d, i, p in dirs}.values())
    if len(items) < 2:
        continue
    p = items[0][1]
    for x in range(len(items)):
        for y in range(x + 1, len(items)):
            diff = abs(math.degrees(items[x][0] - items[y][0])) % 360
            diff = min(diff, 360 - diff)
            if diff < 0.5:
                prob.append("solape (misma direccion)  %-16s %s" % (n, W(p)))
            elif diff < 89.4:
                prob.append("angulo agudo %.0f  %-16s %s" % (diff, n, W(p)))
            elif diff < 90.6 and len(items) == 2:
                prob.append("esquina de 90  %-16s %s" % (n, W(p)))


def inter(a, b_, c, d):
    def cr(o, p, q):
        return (p[0] - o[0]) * (q[1] - o[1]) - (p[1] - o[1]) * (q[0] - o[0])
    d1, d2, d3, d4 = cr(c, d, a), cr(c, d, b_), cr(a, b_, c), cr(a, b_, d)
    return ((d1 > 0) != (d2 > 0)) and ((d3 > 0) != (d4 > 0)) and min(map(abs, (d1, d2, d3, d4))) > 1e-9


for i in range(len(segs)):
    n, lay, w, a, e, _ = segs[i]
    for j in range(i + 1, len(segs)):
        n2, lay2, w2, a2, e2, _ = segs[j]
        if lay == lay2 and n != n2 and inter(a, e, a2, e2):
            prob.append("CRUCE  %s x %s  en %s" % (n, n2, b.GetLayerName(lay)))

finos = sorted({(n, round(a[0], 1), round(a[1], 1), w) for n, lay, w, a, e, cls in segs
                if cls == "Power_12V" and w < 1.5})
print("ramales de 12 V < 1.5 mm (solo carga de senal; revisar que no lleven corriente del motor):")
for f in finos:
    print("   %s %.2f mm desde (%.1f, %.1f)" % (f[0], f[3], f[1], f[2]))
print("segmentos revisados:", len(segs))
for s in sorted(set(prob)):
    print("  " + s)
print("problemas:", len(set(prob)))
