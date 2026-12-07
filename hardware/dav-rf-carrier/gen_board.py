#!/usr/bin/env python3
"""Generate the dav-rf carrier board (KiCad 7+ .kicad_pcb), check it, and draw a preview.

Coordinates are millimetres, x to the right and y downward, viewed from the
top (component) side. The ESP32 socket position is taken from Elegoo's 3D
model of the board (ESP32-30pin.step): rows 25.4 mm apart, board 52.49 x 29.21 mm.
"""
import math, uuid, json, sys

X0, X1 = -3.0, 80.0          # board left and right edges
YT, YB = -1.0, 62.0          # board top and bottom edges
W, H = X1 - X0, YB - YT      # board size: 83 x 63 mm
DX = 5.08                    # everything right of the ESP32 is moved this far right, leaving a clear lane for pin labels
OX, OY = 100.0, 60.0         # where the board sits on the KiCad page
P = 2.54

# ---------------------------------------------------------------- ESP32 ----
# 30-pin DevKit V1, USB toward the bottom edge. Index 0 is the far (antenna) end.
LEFT = ["EN", "VP", "VN", "D34", "D35", "D32", "D33", "D25", "D26", "D27", "D14", "D12", "D13", "GND", "VIN"]
RIGHT = ["D23", "D22", "TX0", "RX0", "D21", "D19", "D18", "D5", "TX2", "RX2", "D4", "D2", "D15", "GND", "3V3"]
Y0 = 12.70
def py(i): return round(Y0 + i * P, 3)
XL, XR_ROW = 10.16, 35.56                # socket rows, 25.4 mm apart (from the 3D model)
XR = [XR_ROW]
# Breakout rows sit 5.08 mm outside the sockets so jumper-wire housings clear
# the edge of the ESP32 board, which overhangs each socket row by 1.9 mm.
XL_BRK, XR_BRK = 5.08, 40.64

# --------------------------------------------------------------- CC1101 ----
# Blue "433M V2.0" module, seen from above with the antenna to the right:
#   1 GND   2 VCC
#   3 GDO0  4 CSN
#   5 SCK   6 MOSI
#   7 MISO  8 GDO2
CC = {1: ("GND", 50.80, 22.86), 2: ("3V3", 53.34, 22.86), 3: ("D32", 50.80, 25.40), 4: ("D5", 53.34, 25.40),
      5: ("D18", 50.80, 27.94), 6: ("D23", 53.34, 27.94), 7: ("D19", 50.80, 30.48), 8: ("D33", 53.34, 30.48)}
CC_NAMES = {1: "GND", 2: "VCC", 3: "GDO0", 4: "CSN", 5: "SCK", 6: "MOSI", 7: "MISO", 8: "GDO2"}
CAP = {"-": ("GND", 50.80, 12.70), "+": ("3V3", 53.34, 12.70)}
HOLES = [(X0 + 4, YT + 4), (X1 - 4, YT + 4), (X0 + 4, YB - 4), (X1 - 4, YB - 4)]

PAD_D, PAD_DRILL = 1.6, 1.0
VIA_D, VIA_DRILL = 0.8, 0.4
PVIA_D, PVIA_DRILL = 1.0, 0.5
SIG, THIN, PWR = 0.4, 0.3, 0.8

nets = ["", "GND", "3V3"] + [n for n in LEFT + RIGHT if n not in ("GND", "3V3")]
NET = {n: i for i, n in enumerate(nets)}

pads, segs, vias = [], [], []      # copper items
def pad(net, x, y, ref, num, square=False): pads.append(dict(net=net, x=x, y=y, ref=ref, num=str(num), square=square))
def seg(net, layer, w, *pts):
    for a, b in zip(pts, pts[1:]): segs.append(dict(net=net, layer=layer, w=w, a=a, b=b))
def via(net, x, y, power=False): vias.append(dict(net=net, x=x, y=y, d=PVIA_D if power else VIA_D, drill=PVIA_DRILL if power else VIA_DRILL))

# ESP32 pads + the short links that tie each pin's holes together
# Each pin's socket hole and breakout hole are linked on the bottom layer.
for i, n in enumerate(LEFT):
    for x in (XL_BRK, XL): pad(n, x, py(i), "U1" if x == XL else "J1", i + 1, square=(i == 0 and x == XL))
    seg(n, "B.Cu", PWR if n in ("GND", "VIN") else SIG, (XL_BRK, py(i)), (XL, py(i)))
for i, n in enumerate(RIGHT):
    for x in XR: pad(n, x, py(i), "U1", 30 - i)
    pad(n, XR_BRK, py(i), "J2", i + 1)
    seg(n, "B.Cu", PWR if n in ("GND", "3V3") else SIG, (XR[0], py(i)), (XR_BRK, py(i)))
for num, (n, x, y) in CC.items(): pad(n, x, y, "U2", num, square=(num == 1))
pad("3V3", CAP["+"][1], CAP["+"][2], "C1", 1, square=True)
pad("GND", CAP["-"][1], CAP["-"][2], "C1", 2)

F, B = "F.Cu", "B.Cu"
# Routing rules:
#  - Tracks leave the right breakout row on the bottom layer, so no top copper
#    runs under the pin labels printed beside that row.
#  - Beyond the labels, horizontal runs are on top and vertical runs on the
#    bottom, joined by vias, so two tracks never cross on one layer.
# x values here are before the DX shift applied below.

# SCK: D18 -> pin 5
seg("D18", B, SIG, (XR_BRK, 27.94), (41.91, 27.94)); via("D18", 41.91, 27.94)
seg("D18", F, SIG, (41.91, 27.94), (50.80, 27.94))
# MISO: D19 -> pin 7 (reached from below)
seg("D19", B, SIG, (XR_BRK, 25.40), (45.72, 25.40), (45.72, 34.29)); via("D19", 45.72, 34.29)
seg("D19", F, SIG, (45.72, 34.29), (50.80, 34.29)); via("D19", 50.80, 34.29)
seg("D19", B, SIG, (50.80, 34.29), (50.80, 30.48))
# CSN: D5 -> pin 4 (reached from the right)
seg("D5", B, SIG, (XR_BRK, 30.48), (43.18, 30.48), (43.18, 36.83)); via("D5", 43.18, 36.83)
seg("D5", F, SIG, (43.18, 36.83), (57.15, 36.83)); via("D5", 57.15, 36.83)
seg("D5", B, SIG, (57.15, 36.83), (57.15, 25.40)); via("D5", 57.15, 25.40)
seg("D5", F, SIG, (57.15, 25.40), (53.34, 25.40))
# MOSI: D23 -> pin 6 (reached from the right)
seg("D23", B, SIG, (XR_BRK, 12.70), (44.45, 12.70), (44.45, 17.78)); via("D23", 44.45, 17.78)
seg("D23", F, SIG, (44.45, 17.78), (59.69, 17.78)); via("D23", 59.69, 17.78)
seg("D23", B, SIG, (59.69, 17.78), (59.69, 27.94)); via("D23", 59.69, 27.94)
seg("D23", F, SIG, (59.69, 27.94), (53.34, 27.94))
# GDO0: D32 -> pin 3, passing under the ESP32 between two pin rows
seg("D32", F, THIN, (XL, 25.40), (11.43, 26.67), (48.26, 26.67), (49.53, 25.40), (50.80, 25.40))
# GDO2: D33 -> pin 8, also under the ESP32, then between socket pins 5 and 7
seg("D33", F, THIN, (XL, 27.94), (11.43, 29.21), (52.07, 29.21), (53.34, 30.48))
# GND: both ESP32 ground pins, the capacitor and pin 1
seg("GND", F, PWR, (XL, py(13)), (XR[0], py(13)))
seg("GND", B, PWR, (XR_BRK, py(13)), (62.23, py(13)), (62.23, 7.62)); via("GND", 62.23, 7.62, True)
seg("GND", F, PWR, (62.23, 7.62), (50.80, 7.62)); via("GND", 50.80, 7.62, True)
seg("GND", B, PWR, (50.80, 7.62), (50.80, 12.70), (50.80, 22.86))
# 3V3: ESP32 3V3 pin, the capacitor and pin 2
seg("3V3", B, PWR, (XR_BRK, py(14)), (64.77, py(14)), (64.77, 5.08)); via("3V3", 64.77, 5.08, True)
seg("3V3", F, PWR, (64.77, 5.08), (53.34, 5.08)); via("3V3", 53.34, 5.08, True)
seg("3V3", B, PWR, (53.34, 5.08), (53.34, 12.70), (53.34, 22.86))

# Apply the rightward shift to everything beyond the right breakout row.
def sx(x): return round(x + DX, 3) if x > 41.0 else x
for p in pads: p["x"] = sx(p["x"])
for v in vias: v["x"] = sx(v["x"])
for s_ in segs: s_["a"] = (sx(s_["a"][0]), s_["a"][1]); s_["b"] = (sx(s_["b"][0]), s_["b"][1])
CC = {k: (n, sx(x), y) for k, (n, x, y) in CC.items()}
CAP = {k: (n, sx(x), y) for k, (n, x, y) in CAP.items()}

# ------------------------------------------------------------- checking ----
def d_pt_seg(p, a, b):
    ax, ay = a; bx, by = b; px, py_ = p
    dx, dy = bx - ax, by - ay
    L2 = dx * dx + dy * dy
    t = 0 if L2 == 0 else max(0, min(1, ((px - ax) * dx + (py_ - ay) * dy) / L2))
    return math.hypot(px - (ax + t * dx), py_ - (ay + t * dy))
def seg_intersect(a, b, c, d):
    def o(p, q, r): return (q[0] - p[0]) * (r[1] - p[1]) - (q[1] - p[1]) * (r[0] - p[0])
    o1, o2, o3, o4 = o(a, b, c), o(a, b, d), o(c, d, a), o(c, d, b)
    return (o1 * o2 < 0) and (o3 * o4 < 0)
def d_seg_seg(a, b, c, d):
    if seg_intersect(a, b, c, d): return 0.0
    return min(d_pt_seg(a, c, d), d_pt_seg(b, c, d), d_pt_seg(c, a, b), d_pt_seg(d, a, b))

shapes = []   # (net, layers, kind, geometry, radius/halfwidth, label)
for p in pads: shapes.append((p["net"], {F, B}, "c", (p["x"], p["y"]), PAD_D / 2, f'pad {p["ref"]}.{p["num"]}'))
for v in vias: shapes.append((v["net"], {F, B}, "c", (v["x"], v["y"]), v["d"] / 2, f'via {v["x"]},{v["y"]}'))
for s in segs: shapes.append((s["net"], {s["layer"]}, "s", (s["a"], s["b"]), s["w"] / 2, f'track {s["net"]} {s["layer"]} {s["a"]}->{s["b"]}'))

def gap(s1, s2):
    k1, g1, r1 = s1[2], s1[3], s1[4]; k2, g2, r2 = s2[2], s2[3], s2[4]
    if k1 == "c" and k2 == "c": d = math.hypot(g1[0] - g2[0], g1[1] - g2[1])
    elif k1 == "c": d = d_pt_seg(g1, *g2)
    elif k2 == "c": d = d_pt_seg(g2, *g1)
    else: d = d_seg_seg(g1[0], g1[1], g2[0], g2[1])
    return d - r1 - r2

MIN_CLEAR, problems, worst = 0.25, [], (9, "")
parent = list(range(len(shapes)))
def find(i):
    while parent[i] != i: parent[i] = parent[parent[i]]; i = parent[i]
    return i
for i in range(len(shapes)):
    for j in range(i + 1, len(shapes)):
        a, b = shapes[i], shapes[j]
        if not (a[1] & b[1]): continue
        g = gap(a, b)
        if a[0] == b[0]:
            if g <= 1e-6: parent[find(i)] = find(j)
        else:
            if g < worst[0]: worst = (g, f"{a[5]}  vs  {b[5]}")
            if g < MIN_CLEAR: problems.append(f"clearance {g:.3f} mm: {a[5]} vs {b[5]}")
for n in nets[1:]:
    comps = {find(i) for i, s in enumerate(shapes) if s[0] == n}
    used = any(s[0] == n and s[2] != "c" or False for s in shapes)
    if len(comps) > 1:
        # a net is allowed to be several islands only if each island is just one pin's own holes
        problems.append(f"net {n} is in {len(comps)} separate pieces")
for s in shapes:   # board edge and mounting holes
    pts = [s[3]] if s[2] == "c" else list(s[3])
    for (x, y) in pts:
        if min(x - X0, y - YT, X1 - x, YB - y) - s[4] < 0.5: problems.append(f"too close to board edge: {s[5]}")
    for (hx, hy) in HOLES:
        d = (math.hypot(s[3][0] - hx, s[3][1] - hy) if s[2] == "c" else d_pt_seg((hx, hy), *s[3])) - s[4] - 1.6
        if d < 1.5: problems.append(f"too close to mounting hole: {s[5]}")
# intended connections
want = {1: "GND", 2: "3V3", 3: "D32", 4: "D5", 5: "D18", 6: "D23", 7: "D19", 8: "D33"}
assert all(CC[k][0] == v for k, v in want.items())

print(f"{len(pads)} pads, {len(segs)} track segments, {len(vias)} vias, {len(nets) - 1} nets")
print(f"smallest copper clearance: {worst[0]:.3f} mm  ({worst[1]})")
print("PROBLEMS:" if problems else "checks passed: every net is one connected piece, clearances >= %.2f mm" % MIN_CLEAR)
for p in problems: print("  ", p)

# --------------------------------------------------------------- KiCad ----
def U(): return str(uuid.uuid4())
def XY(x, y): return f"{x + OX:.3f} {y + OY:.3f}"
out = []
out.append('(kicad_pcb (version 20221018) (generator pcbnew)')
out.append('  (general (thickness 1.6))')
out.append('  (paper "A4")')
out.append('  (title_block (title "dav-rf carrier: ESP32 DevKit V1 + CC1101") (rev "C") (date "2026-12-06"))')
out.append('  (layers')
for l in ['(0 "F.Cu" signal)', '(31 "B.Cu" signal)', '(32 "B.Adhes" user "B.Adhesive")', '(33 "F.Adhes" user "F.Adhesive")',
          '(34 "B.Paste" user)', '(35 "F.Paste" user)', '(36 "B.SilkS" user "B.Silkscreen")', '(37 "F.SilkS" user "F.Silkscreen")',
          '(38 "B.Mask" user)', '(39 "F.Mask" user)', '(40 "Dwgs.User" user "User.Drawings")', '(41 "Cmts.User" user "User.Comments")',
          '(42 "Eco1.User" user "User.Eco1")', '(43 "Eco2.User" user "User.Eco2")', '(44 "Edge.Cuts" user)', '(45 "Margin" user)',
          '(46 "B.CrtYd" user "B.Courtyard")', '(47 "F.CrtYd" user "F.Courtyard")', '(48 "B.Fab" user)', '(49 "F.Fab" user)']:
    out.append('    ' + l)
out.append('  )')
out.append('  (setup (pad_to_mask_clearance 0))')
for i, n in enumerate(nets): out.append(f'  (net {i} "{n}")')

def fp_text(kind, text, x, y, layer, size=1.0, hide=False):
    return (f'    (fp_text {kind} "{text}" (at {x:.3f} {y:.3f}) (layer "{layer}"){" hide" if hide else ""}\n'
            f'      (effects (font (size {size} {size}) (thickness {size * 0.15:.3f}))) (tstamp {U()}))')
def footprint(name, ref, value, ax, ay, plist, ref_at, lines=()):
    o = [f'  (footprint "dav_rf:{name}" (layer "F.Cu") (tstamp {U()}) (at {XY(ax, ay)})', '    (attr through_hole)',
         fp_text("reference", ref, ref_at[0], ref_at[1], "F.SilkS"), fp_text("value", value, 0, 0, "F.Fab", hide=True)]
    for (x1, y1, x2, y2) in lines:
        o.append(f'    (fp_line (start {x1 - ax:.3f} {y1 - ay:.3f}) (end {x2 - ax:.3f} {y2 - ay:.3f}) (stroke (width 0.15) (type solid)) (layer "F.SilkS") (tstamp {U()}))')
    for p in plist:
        shape = "rect" if p["square"] else "circle"
        o.append(f'    (pad "{p["num"]}" thru_hole {shape} (at {p["x"] - ax:.3f} {p["y"] - ay:.3f}) (size {PAD_D} {PAD_D}) (drill {PAD_DRILL}) '
                 f'(layers "*.Cu" "*.Mask") (net {NET[p["net"]]} "{p["net"]}") (tstamp {U()}))')
    o.append('  )')
    return "\n".join(o)
def rect(x1, y1, x2, y2): return [(x1, y1, x2, y1), (x2, y1, x2, y2), (x2, y2, x1, y2), (x1, y2, x1, y1)]

# ESP32 board outline from the 3D model: 14.605 mm either side of the centre
# line, 8.374 mm beyond the first pins and 8.558 mm beyond the last.
ESP_CX = (XL + XR_ROW) / 2
ESP_OUT = (ESP_CX - 14.605, Y0 - 8.374, ESP_CX + 14.605, py(14) + 8.558)
CC_OUT = (48.6 + DX, 19.2, X1 - 0.6, 34.2)  # module outline, cut at the board edge
by_ref = lambda r: [p for p in pads if p["ref"] == r]
out.append(footprint("ESP32_DevKitV1_30pin", "U1", "ESP32 DevKit V1 (30 pin)", XL, Y0, by_ref("U1"), (12.7, -10.0), rect(*ESP_OUT)))
out.append(footprint("PinHeader_1x15_breakout", "J1", "Left breakout", XL_BRK, Y0, by_ref("J1"), (0, -2.4)))
out.append(footprint("PinHeader_1x15_breakout", "J2", "Right breakout", XR_BRK, Y0, by_ref("J2"), (0, -2.4)))
out.append(footprint("CC1101_433M_V2_2x4", "U2", "CC1101 433M V2.0", CC[1][1], CC[1][2], by_ref("U2"), (13.5, -1.9), rect(*CC_OUT)))
out.append(footprint("C_Radial_P2.54", "C1", "10uF", CAP["+"][1], CAP["+"][2], by_ref("C1"), (4.6, 0)))
for k, (hx, hy) in enumerate(HOLES):
    out.append(f'  (footprint "dav_rf:MountingHole_3.2mm_M3" (layer "F.Cu") (tstamp {U()}) (at {XY(hx, hy)})\n    (attr exclude_from_pos_files exclude_from_bom)\n'
               + fp_text("reference", f"H{k + 1}", 0, 3.0, "F.SilkS", hide=True) + "\n" + fp_text("value", "M3", 0, 0, "F.Fab", hide=True) + "\n"
               f'    (pad "" np_thru_hole circle (at 0 0) (size 3.2 3.2) (drill 3.2) (layers "*.Cu" "*.Mask") (tstamp {U()}))\n  )')

for (x1, y1, x2, y2) in rect(X0, YT, X1, YB):
    out.append(f'  (gr_line (start {XY(x1, y1)}) (end {XY(x2, y2)}) (stroke (width 0.1) (type solid)) (layer "Edge.Cuts") (tstamp {U()}))')
texts = []   # (text, x, y, size, justify)
for i, n in enumerate(LEFT): texts.append((n, XL_BRK - 1.4, py(i), 0.9, "right"))
for i, n in enumerate(RIGHT): texts.append((n, XR_BRK + 1.46, py(i), 0.9, "left"))
# The radio's pin names are printed as a legend below the module, where they
# stay readable with the module plugged in and nothing runs underneath.
LEG_X, LEG_Y = CC[1][1] - 2.2, 40.2
texts.append(("CC1101 PINS", LEG_X, LEG_Y, 0.9, "left"))
for r, (a_, b_) in enumerate(((1, 2), (3, 4), (5, 6), (7, 8))):
    texts.append((f"{a_} {CC_NAMES[a_]}", LEG_X, LEG_Y + 1.7 + r * 1.5, 0.8, "left"))
    texts.append((f"{b_} {CC_NAMES[b_]}", LEG_X + 7.0, LEG_Y + 1.7 + r * 1.5, 0.8, "left"))
texts += [("1", CC[1][1] - 1.5, CC[1][2] - 1.5, 0.8, None),
          ("+", CAP["+"][1] + 1.9, 12.70, 1.2, "left"), ("ANTENNA END", ESP_CX, ESP_OUT[1] + 1.6, 1.0, None),
          ("USB END", ESP_CX, ESP_OUT[3] - 1.6, 1.0, None), ("ESP32 DEVKIT V1", ESP_CX, 33.0, 1.2, None),
          ("CC1101 433M", CC[1][1] + 13.5, 31.9, 0.9, None), ("ANTENNA >", X1 - 4.6, 37.0, 0.9, None),
          ("dav-rf carrier  rev C", 62.0, YB - 3.4, 1.0, None)]
for (t, x, y, s, j) in texts:
    just = f' (justify {j})' if j else ''
    out.append(f'  (gr_text "{t}" (at {XY(x, y)}) (layer "F.SilkS") (tstamp {U()})\n    (effects (font (size {s} {s}) (thickness {s * 0.15:.3f})){just}))')
for s in segs:
    out.append(f'  (segment (start {XY(*s["a"])}) (end {XY(*s["b"])}) (width {s["w"]}) (layer "{s["layer"]}") (net {NET[s["net"]]}) (tstamp {U()}))')
for v in vias:
    out.append(f'  (via (at {XY(v["x"], v["y"])}) (size {v["d"]}) (drill {v["drill"]}) (layers "F.Cu" "B.Cu") (net {NET[v["net"]]}) (tstamp {U()}))')
out.append(')')
pcb = "\n".join(out) + "\n"
assert pcb.count("(") == pcb.count(")"), "unbalanced parentheses"
open("dav-rf-carrier.kicad_pcb", "w").write(pcb)
open("dav-rf-carrier.kicad_pro", "w").write(json.dumps({"meta": {"filename": "dav-rf-carrier.kicad_pro", "version": 1}}, indent=2) + "\n")

# ------------------------------------------------------------- preview ----
S = 12   # pixels per mm
def e(s): return s.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")
sv = [f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="{X0 - 3} {YT - 3} {W + 18} {H + 12}" width="{(W + 18) * S}" height="{(H + 12) * S}" font-family="Helvetica, Arial, sans-serif">',
      f'<rect x="{X0 - 3}" y="{YT - 3}" width="{W + 18}" height="{H + 12}" fill="#f4f4f1"/>',
      f'<rect x="{X0}" y="{YT}" width="{W}" height="{H}" rx="0.6" fill="#1d6b45" stroke="#0e3b26" stroke-width="0.2"/>']
x1, y1, x2, y2 = ESP_OUT; sv.append(f'<rect x="{x1}" y="{y1}" width="{x2 - x1}" height="{y2 - y1}" fill="none" stroke="#ffffff" stroke-width="0.15" stroke-dasharray="0.8 0.5" opacity="0.8"/>')
mx = 48.6 + DX
sv.append(f'<rect x="{mx}" y="19.2" width="28" height="15" fill="#2b5fb3" fill-opacity="0.18" stroke="#ffffff" stroke-width="0.15" stroke-dasharray="0.8 0.5"/>')
sv.append(f'<rect x="{mx + 28}" y="24.2" width="9" height="5" fill="#c9a227" fill-opacity="0.5" stroke="#8a6d12" stroke-width="0.15"/>')
for layer, col in ((B, "#5aa9e6"), (F, "#e0563b")):
    for s in segs:
        if s["layer"] == layer:
            sv.append(f'<line x1="{s["a"][0]}" y1="{s["a"][1]}" x2="{s["b"][0]}" y2="{s["b"][1]}" stroke="{col}" stroke-width="{s["w"]}" stroke-linecap="round"/>')
for v in vias: sv.append(f'<circle cx="{v["x"]}" cy="{v["y"]}" r="{v["d"] / 2}" fill="#d9d9d9"/><circle cx="{v["x"]}" cy="{v["y"]}" r="{v["drill"] / 2}" fill="#1d6b45"/>')
for p in pads:
    if p["square"]: sv.append(f'<rect x="{p["x"] - 0.8}" y="{p["y"] - 0.8}" width="1.6" height="1.6" fill="#e6c14b"/>')
    else: sv.append(f'<circle cx="{p["x"]}" cy="{p["y"]}" r="0.8" fill="#e6c14b"/>')
    sv.append(f'<circle cx="{p["x"]}" cy="{p["y"]}" r="0.5" fill="#12261b"/>')
for (hx, hy) in HOLES: sv.append(f'<circle cx="{hx}" cy="{hy}" r="1.6" fill="#f4f4f1" stroke="#0e3b26" stroke-width="0.2"/>')
for (t, x, y, s, j) in texts:
    anchor = {"right": "end", "left": "start", None: "middle"}[j]
    sv.append(f'<text x="{x}" y="{y + s * 0.36}" font-size="{s * 1.15}" fill="#ffffff" text-anchor="{anchor}">{e(t)}</text>')
sv.append(f'<text x="{CAP["-"][1] - 1.6}" y="13.1" font-size="1.0" fill="#ffffff" text-anchor="end">C1</text>')
ly = H - 1.2
ly = YB + 4.2
sv.append(f'<g font-size="1.5" fill="#333"><line x1="2" y1="{ly}" x2="7" y2="{ly}" stroke="#e0563b" stroke-width="0.6"/><text x="8" y="{ly + 0.5}">top copper</text>'
          f'<line x1="24" y1="{ly}" x2="29" y2="{ly}" stroke="#5aa9e6" stroke-width="0.6"/><text x="30" y="{ly + 0.5}">bottom copper</text>'
          f'<circle cx="49" cy="{ly}" r="0.8" fill="#e6c14b"/><text x="51" y="{ly + 0.5}">socket hole</text>'
          f'<circle cx="66" cy="{ly}" r="0.5" fill="#d9d9d9" stroke="#888" stroke-width="0.1"/><text x="68" y="{ly + 0.5}">via (joins top and bottom)</text></g>')
sv.append('</svg>')
open("dav-rf-carrier-preview.svg", "w").write("\n".join(sv))
sys.exit(1 if problems else 0)
