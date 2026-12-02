#!/bin/bash
# Export everything a board house, DigiKey and the case model need from the KiCad files.
# Run from hardware/pcb after a rebuild (README.md, "Rebuilding").
set -euo pipefail
KC=${KC:-/Applications/KiCad/KiCad.app/Contents/MacOS/kicad-cli}
B=hw787_carrier
q() { "$@" 2>&1 | grep -iv fontconfig || true; }
rm -rf gerbers && mkdir -p gerbers fab 3d docs ../enclosure/ref
q $KC pcb drc --schematic-parity -o docs/drc_report.txt $B.kicad_pcb
q $KC pcb export gerbers -o gerbers/ -l F.Cu,B.Cu,F.Mask,B.Mask,F.SilkS,B.SilkS,Edge.Cuts --subtract-soldermask --check-zones $B.kicad_pcb
q $KC pcb export drill -o gerbers/ --format excellon --excellon-separate-th --generate-map --map-format gerberx2 $B.kicad_pcb
rm -f fab/${B}_gerbers.zip && (cd gerbers && zip -q ../fab/${B}_gerbers.zip *)
q $KC pcb export pdf --mode-single --black-and-white --drill-shape-opt 2 -l Edge.Cuts,F.SilkS,F.Mask,F.Fab -o fab/check_1to1_front_view.pdf $B.kicad_pcb
q $KC pcb export pdf --mode-single --mirror --black-and-white --drill-shape-opt 2 -l Edge.Cuts,F.Mask,F.SilkS -o fab/check_1to1_mirrored_lay_on_HW787_back.pdf $B.kicad_pcb
q $KC pcb export pdf --mode-single --mirror --black-and-white --drill-shape-opt 2 -l Edge.Cuts,B.SilkS,B.Fab,B.Mask -o fab/assembly_back_view.pdf $B.kicad_pcb
q $KC sch export pdf -o fab/${B}_schematic.pdf $B.kicad_sch
q $KC pcb export step -f -o 3d/$B.step $B.kicad_pcb
q $KC pcb export glb -f --include-pads --include-silkscreen -o ../enclosure/ref/$B.glb $B.kicad_pcb
q $KC pcb render --side top --width 1600 --height 900 --quality basic -o docs/carrier_front.png $B.kicad_pcb
q $KC pcb render --side bottom --width 1600 --height 900 --quality basic -o docs/carrier_back.png $B.kicad_pcb
grep -E "^Found" docs/drc_report.txt || head -5 docs/drc_report.txt
