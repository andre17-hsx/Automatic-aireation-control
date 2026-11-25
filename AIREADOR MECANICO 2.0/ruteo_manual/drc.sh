#!/bin/bash
# uso: drc.sh <pcb>  -> resumen de violaciones agrupadas
K="C:/Program Files/KiCad/10.0/bin/kicad-cli.exe"
PY="C:/Program Files/KiCad/10.0/bin/python.exe"
"$K" pcb drc --format json --schematic-parity --severity-all -o drc.json "$1" >/dev/null 2>&1
"$PY" - <<'PY'
import json, collections
d = json.load(open("drc.json", encoding="utf-8"))
c = collections.Counter(v["type"] for v in d["violations"])
print("violaciones:", dict(c))
print("sin conectar:", len(d.get("unconnected_items", [])), " paridad:", len(d.get("schematic_parity", [])))
for v in d["violations"]:
    if v["type"] in ("courtyards_overlap", "silk_overlap", "silk_over_copper", "silk_edge_clearance", "text_height", "text_thickness", "lib_footprint_mismatch", "lib_footprint_issues"):
        continue
    its = "; ".join(i["description"][:70] + " @(%.2f,%.2f)" % (i["pos"]["x"], i["pos"]["y"]) for i in v["items"])
    print(" ", v["type"], "|", v["description"][:60], "|", its)
for u in d.get("unconnected_items", []):
    print("  UNCONN", "; ".join(i["description"][:60] + " @(%.2f,%.2f)" % (i["pos"]["x"], i["pos"]["y"]) for i in u["items"]))
PY
