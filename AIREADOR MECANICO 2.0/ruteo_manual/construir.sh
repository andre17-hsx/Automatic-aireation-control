#!/bin/bash
# Genera el PCB ruteado a mano, lo revisa y lo copia al proyecto 2.0.
# (Se trabaja en esta carpeta: pcbnew.SaveBoard reescribe el .kicad_pro que haya junto al .kicad_pcb.)
set -e
cd "$(dirname "$0")"
PY="C:/Program Files/KiCad/10.0/bin/python.exe"
cp ../mechanical_aereator_SMD.kicad_pro base_colocacion.kicad_pro
"$PY" gen_ruteo.py ruteado.kicad_pcb
cp base_colocacion.kicad_pro ruteado.kicad_pro
"$PY" check_ruteo.py ruteado.kicad_pcb
./drc.sh ruteado.kicad_pcb
cp ruteado.kicad_pcb ../mechanical_aereator_SMD.kicad_pcb
echo "copiado a ../mechanical_aereator_SMD.kicad_pcb"
