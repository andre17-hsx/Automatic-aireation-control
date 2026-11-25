"""Utilidades para el ruteo manual del PCB 2.0 (sin autoruteador).

Cada pista se escribe como una lista de puntos (mm absolutos del PCB) o
referencias de pad ("R1.2"). Las esquinas de 90 grados se sustituyen
automaticamente por un tramo a 45 (ruteo octilineal), como en la balanza.
"""
import math
import pcbnew

V = pcbnew.VECTOR2I_MM
IU = pcbnew.FromMM
MM = pcbnew.ToMM
F, B = pcbnew.F_Cu, pcbnew.B_Cu

# anchos por clase (mm)
SIG, GNDW, P5, P12 = 0.4, 1.0, 0.8, 2.0

b = None
log = []


def load(path):
    global b
    b = pcbnew.LoadBoard(path)
    for t in list(b.GetTracks()):
        b.Remove(t)
    return b


def place(ref, x, y, rot):
    f = b.FindFootprintByReference(ref)
    f.SetPosition(V(x, y))
    f.SetOrientationDegrees(rot)


def pad(spec):
    ref, num = spec.split(".")
    f = b.FindFootprintByReference(ref)
    p = next(p for p in f.Pads() if p.GetNumber() == num)
    return (round(MM(p.GetPosition().x), 4), round(MM(p.GetPosition().y), 4))


def P(p):
    return pad(p) if isinstance(p, str) else (float(p[0]), float(p[1]))


def net(name):
    return b.GetNetsByName()[name]


def _dir(a, c):
    dx, dy = c[0] - a[0], c[1] - a[1]
    L = math.hypot(dx, dy)
    return (dx / L, dy / L), L


def chamfer(pts, c_max=1.0):
    """Sustituye cada esquina de 90 grados (o mas cerrada) por un tramo a 45."""
    out = [pts[0]]
    for i in range(1, len(pts) - 1):
        a, m, n = out[-1], pts[i], pts[i + 1]
        (u1, L1), (u2, L2) = _dir(m, a), _dir(m, n)
        cosang = u1[0] * u2[0] + u1[1] * u2[1]
        if cosang > -0.5:            # angulo interior <= ~120: esquina a suavizar
            c = min(c_max, 0.45 * L1, 0.45 * L2)
            out.append((m[0] + u1[0] * c, m[1] + u1[1] * c))
            out.append((m[0] + u2[0] * c, m[1] + u2[1] * c))
        else:
            out.append(m)
    out.append(pts[-1])
    return out


def _octo(a, c):
    ang = math.degrees(math.atan2(c[1] - a[1], c[0] - a[0])) % 45
    return min(ang, 45 - ang) < 0.6


def track(netname, layer, w, *pts, c=1.0, check=True):
    raw = list(pts)
    pts = [P(p) for p in pts]
    # alinear con el centro exacto del pad el punto libre vecino (evita giros de decimas de grado)
    for i, r in enumerate(raw):
        if not isinstance(r, str):
            continue
        for j in (i - 1, i + 1):
            if 0 <= j < len(raw) and not isinstance(raw[j], str):
                (px, py), (qx, qy) = pts[i], pts[j]
                if 0 < abs(qx - px) < 0.08:
                    pts[j] = (px, qy)
                elif 0 < abs(qy - py) < 0.08:
                    pts[j] = (qx, py)
    pts = [p for i, p in enumerate(pts) if i == 0 or math.hypot(p[0] - pts[i - 1][0], p[1] - pts[i - 1][1]) > 1e-4]
    pts = chamfer(pts, c) if c else pts
    ni = net(netname)
    for a, e in zip(pts, pts[1:]):
        if check and not _octo(a, e):
            log.append("no octilineal %s (%.2f,%.2f)->(%.2f,%.2f)" % (netname, a[0], a[1], e[0], e[1]))
        t = pcbnew.PCB_TRACK(b)
        t.SetStart(V(*a)); t.SetEnd(V(*e)); t.SetWidth(IU(w))
        t.SetLayer(layer); t.SetNet(ni)
        b.Add(t)
    return pts


def via(netname, x, y, d=0.8, drill=0.4):
    if isinstance(x, str):
        x, y = pad(x)
    v = pcbnew.PCB_VIA(b)
    v.SetPosition(V(x, y)); v.SetWidth(IU(d)); v.SetDrill(IU(drill))
    v.SetLayerPair(F, B); v.SetNet(net(netname))
    b.Add(v)
    return (x, y)


def save(path, fill=True):
    if fill:
        for z in b.Zones():
            z.SetIslandRemovalMode(pcbnew.ISLAND_REMOVAL_MODE_ALWAYS)
        pcbnew.ZONE_FILLER(b).Fill(b.Zones())
    pcbnew.SaveBoard(path, b)
    for l in log:
        print("AVISO", l)
