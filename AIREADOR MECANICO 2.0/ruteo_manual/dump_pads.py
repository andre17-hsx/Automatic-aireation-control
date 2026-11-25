import sys, rlib, colocacion
from rlib import MM
b = rlib.load("base_colocacion.kicad_pcb"); colocacion.aplicar()
for f in sorted(b.GetFootprints(), key=lambda f: f.GetReference()):
    rows = []
    for p in f.Pads():
        bb = p.GetBoundingBox()
        rows.append("%s:%s(%.2f,%.2f)[%.2f-%.2f,%.2f-%.2f]%s" % (p.GetNumber(), p.GetNetname().replace("Net-","")[:10] or "nc",
            MM(p.GetPosition().x), MM(p.GetPosition().y), MM(bb.GetLeft()), MM(bb.GetRight()), MM(bb.GetTop()), MM(bb.GetBottom()),
            "T" if p.GetAttribute()==0 else ""))
    print(f.GetReference(), " ".join(rows))
