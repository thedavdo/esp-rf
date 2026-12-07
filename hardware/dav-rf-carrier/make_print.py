#!/usr/bin/env python3
"""Make a true-size (1:1) paper template from dav-rf-carrier.kicad_pcb."""
import re
OX, OY = 100.0, 60.0
pcb = open("dav-rf-carrier.kicad_pcb").read()
pads, holes = [], []
for fp in re.finditer(r'\(footprint "([^"]+)".*?\(at ([-\d.]+) ([-\d.]+)\)(.*?)\n  \)', pcb, re.S):
    fx, fy = float(fp.group(2)) - OX, float(fp.group(3)) - OY
    for p in re.finditer(r'\(pad "([^"]*)" (\w+) (\w+) \(at ([-\d.]+) ([-\d.]+)\) \(size ([-\d.]+)', fp.group(4)):
        x, y = fx + float(p.group(4)), fy + float(p.group(5))
        (holes if p.group(2) == "np_thru_hole" else pads).append((x, y, p.group(3) == "rect", "breakout" in fp.group(1)))
edges = [tuple(float(v) - o for v, o in zip(m.groups(), (OX, OY, OX, OY))) for m in re.finditer(r'\(gr_line \(start ([-\d.]+) ([-\d.]+)\) \(end ([-\d.]+) ([-\d.]+)\).*?"Edge.Cuts"', pcb)]
X0 = min(min(e[0], e[2]) for e in edges); X1 = max(max(e[0], e[2]) for e in edges)
YT = min(min(e[1], e[3]) for e in edges); YB = max(max(e[1], e[3]) for e in edges)
texts = re.findall(r'\(gr_text "([^"]+)" \(at ([-\d.]+) ([-\d.]+)\).*?\(size ([-\d.]+).*?\)\)(?: \(justify (\w+)\))?', pcb, re.S)
print(len(pads), "pads,", len(holes), "mounting holes, board", X1 - X0, "x", YB - YT, "mm")

PW, PH = 215.9, 279.4          # US Letter, portrait
bx, by = (PW - (X1 - X0)) / 2 - X0, 38 - YT   # where board coordinate (0,0) lands on the page
def e(s): return s.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")
s = [f'<svg xmlns="http://www.w3.org/2000/svg" width="{PW}mm" height="{PH}mm" viewBox="0 0 {PW} {PH}" font-family="Helvetica, Arial, sans-serif">',
     f'<rect width="{PW}" height="{PH}" fill="#fff"/>',
     f'<text x="{PW / 2}" y="16" font-size="5" text-anchor="middle" font-weight="bold">dav-rf carrier rev C: 1:1 fit check</text>',
     f'<text x="{PW / 2}" y="23" font-size="3.2" text-anchor="middle">Print at 100% / "Actual size". Do not use "Fit to page".</text>',
     f'<g transform="translate({bx} {by})">',
     f'<rect x="{X0}" y="{YT}" width="{X1 - X0}" height="{YB - YT}" fill="none" stroke="#000" stroke-width="0.3"/>',
     # ESP32 and CC1101 outlines (from the generator)
     '<rect x="8.255" y="4.326" width="29.21" height="52.492" fill="none" stroke="#000" stroke-width="0.2" stroke-dasharray="1.2 0.8"/>',
     '<rect x="53.68" y="19.2" width="28" height="15" fill="none" stroke="#000" stroke-width="0.2" stroke-dasharray="1.2 0.8"/>',
     '<rect x="81.68" y="24.2" width="9" height="5" fill="none" stroke="#000" stroke-width="0.2" stroke-dasharray="0.6 0.6"/>',
     '<text x="22.86" y="40" font-size="2.4" text-anchor="middle" fill="#666">ESP32 outline</text>',
     '<text x="10.16" y="9.4" font-size="1.7" text-anchor="middle" font-weight="bold">ESP32</text><text x="10.16" y="11.2" font-size="1.7" text-anchor="middle" font-weight="bold">pins</text>',
     '<text x="35.56" y="9.4" font-size="1.7" text-anchor="middle" font-weight="bold">ESP32</text><text x="35.56" y="11.2" font-size="1.7" text-anchor="middle" font-weight="bold">pins</text>',
     '<text x="5.08" y="52.5" font-size="1.3" text-anchor="middle" fill="#888">breakout</text>',
     '<text x="40.64" y="52.5" font-size="1.3" text-anchor="middle" fill="#888">breakout</text>',
     '<text x="70" y="22.6" font-size="1.8" text-anchor="middle" fill="#666">CC1101 outline</text>',
     '<text x="86.2" y="33" font-size="1.6" text-anchor="middle" fill="#666">antenna</text>']
for (x, y, sq, brk) in pads:
    if brk:   # breakout holes: drawn faint so they are not mistaken for the sockets
        s.append(f'<circle cx="{x:.3f}" cy="{y:.3f}" r="0.5" fill="none" stroke="#999" stroke-width="0.15"/>')
        continue
    if sq: s.append(f'<rect x="{x - 0.8:.3f}" y="{y - 0.8:.3f}" width="1.6" height="1.6" fill="none" stroke="#000" stroke-width="0.15"/>')
    else: s.append(f'<circle cx="{x:.3f}" cy="{y:.3f}" r="0.8" fill="none" stroke="#000" stroke-width="0.15"/>')
    s.append(f'<circle cx="{x:.3f}" cy="{y:.3f}" r="0.5" fill="#000"/>')
for (x, y, _, _b) in holes:
    s.append(f'<circle cx="{x:.3f}" cy="{y:.3f}" r="1.6" fill="none" stroke="#000" stroke-width="0.2"/>'
             f'<line x1="{x - 2.4}" y1="{y}" x2="{x + 2.4}" y2="{y}" stroke="#000" stroke-width="0.1"/><line x1="{x}" y1="{y - 2.4}" x2="{x}" y2="{y + 2.4}" stroke="#000" stroke-width="0.1"/>')
for (t, x, y, size, just) in texts:
    x, y, size = float(x) - OX, float(y) - OY, float(size)
    anchor = {"right": "end", "left": "start", "": "middle"}[just]
    s.append(f'<text x="{x:.3f}" y="{y + size * 0.36:.3f}" font-size="{size * 1.15:.2f}" text-anchor="{anchor}">{e(t)}</text>')
s.append('</g>')
# scale check: a 50 mm bar and a 2 inch bar
y0 = by + YB + 16
s.append(f'<g stroke="#000" stroke-width="0.3"><line x1="40" y1="{y0}" x2="90" y2="{y0}"/><line x1="40" y1="{y0 - 2}" x2="40" y2="{y0 + 2}"/><line x1="90" y1="{y0 - 2}" x2="90" y2="{y0 + 2}"/>'
         f'<line x1="120" y1="{y0}" x2="170.8" y2="{y0}"/><line x1="120" y1="{y0 - 2}" x2="120" y2="{y0 + 2}"/><line x1="170.8" y1="{y0 - 2}" x2="170.8" y2="{y0 + 2}"/></g>')
s.append(f'<text x="65" y="{y0 + 6}" font-size="3.2" text-anchor="middle">this line is exactly 50 mm</text>')
s.append(f'<text x="145.4" y="{y0 + 6}" font-size="3.2" text-anchor="middle">this line is exactly 2 inches</text>')
notes = ["1. Measure one of the two lines with a ruler. If it is off, the print was scaled; print again at 100%.",
         "2. Set the ESP32 on the page, USB end at the bottom. Its pins go on the two columns of solid black dots",
         "    marked ESP32 pins (25.4 mm apart), and the board should cover the dashed ESP32 outline.",
         "3. Set the CC1101 on its 2 x 4 block of dots, antenna pointing right. Pin 1 is the square, top left.",
         "4. The faint grey circles are the breakout rows. Ignore them for this check."]
for i, n in enumerate(notes): s.append(f'<text x="24" y="{y0 + 18 + i * 5.2}" font-size="3.2">{e(n)}</text>')
s.append('</svg>')
open("dav-rf-carrier-1to1.svg", "w").write("\n".join(s))
