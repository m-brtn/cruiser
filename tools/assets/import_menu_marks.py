"""Export the manufacturer marks to the studio atlas with rsvg-convert.

Run python3 tools/assets/import_menu_marks.py ../cruiser-site [../saltmarsh] from the game directory.
"""

from pathlib import Path
import re
import subprocess
import sys
from xml.etree import ElementTree as ET

site = Path(sys.argv[1])
library = Path(sys.argv[2]) if len(sys.argv) > 2 else site.parent / "saltmarsh"
# ShowMark in BoatShow.h uses this order. The boat and studio share one Ternwick drawing.
marks = [(site / f"content/brands/{name}/{name}.svg").read_text()
         for name in ("saltwind", "cay-aircraft", "bluefin")]
ET.register_namespace("", "http://www.w3.org/2000/svg")
sheet = ET.parse(library / "Detail/Surfaces/Liveries/pilot-sign.svg")
ternwick = sheet.find(".//{http://www.w3.org/2000/svg}svg[@id='ternwick']")
if ternwick is None:
    raise SystemExit("Missing Ternwick maker mark in pilot-sign.svg")
marks.append(ET.tostring(ternwick, encoding="unicode"))

rows = []
for i, svg in enumerate(marks):
    svg = re.sub(r' (width|height)="[0-9]+"', '', svg, count=2)
    # Lift the dark inks and the orange bow for the black studio.
    for ink, light in (("#101d22", "#f2fffc"), ("#073c42", "#b8eee9"), ("#102348", "#89caff"),
                       ("#192c38", "#f3f5ef"), ("#dc471a", "#ff7038")):
        svg = svg.replace(ink, light)
    # Centre each mark within a strip. Leave room for filtering across lower mip levels.
    rows.append(svg.replace('<svg ', f'<svg x="32" y="{320*i+12}" width="960" height="296" ', 1))

atlas = f'<svg xmlns="http://www.w3.org/2000/svg" width="1024" height="{320 * len(rows)}">{"".join(rows)}</svg>'
target = Path(__file__).resolve().parents[2] / "assets_src/menu/makers.png"
subprocess.run(["rsvg-convert", "-o", target], input=atlas.encode(), check=True)
