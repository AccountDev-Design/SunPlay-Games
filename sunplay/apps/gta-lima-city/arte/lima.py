#!/usr/bin/env python3
"""Ilustracion de la portada: Lima de punta a punta al caer la tarde, del puerto del Callao a los cerros de San Juan de Lurigancho. Una sola escena, no un mosaico.

    python3 arte/lima.py SALIDA.svg [ANCHO ALTO]

Todo esta dibujado aqui, forma a forma: no sale de ninguna fotografia, ni de Street View, ni de un generador de imagenes. De izquierda a derecha:
  Callao (gruas y barco) - Costa Verde y el faro de Miraflores - Puente de los Suspiros, en Barranco - Catedral y balcones del Centro - torres de San Isidro -
  cerro San Cristobal - Linea 1 - laderas de Lima Este y SJL; delante, la via con su trafico, y detras, los Andes."""
import math
import random
import sys

W, H = 1600, 900
HZ = 560
R = random.Random(1535)                              # el ano en que se fundo la ciudad
o = []
put = o.append


def poly(p, f, extra=""):
    put(f'<polygon points="{" ".join(f"{x:.1f},{y:.1f}" for x, y in p)}" fill="{f}" {extra}/>')


def rect(x, y, w, h, f, extra=""):
    put(f'<rect x="{x:.1f}" y="{y:.1f}" width="{w:.1f}" height="{h:.1f}" fill="{f}" {extra}/>')


def line(x0, y0, x1, y1, c, w=1.0, extra=""):
    put(f'<line x1="{x0:.1f}" y1="{y0:.1f}" x2="{x1:.1f}" y2="{y1:.1f}" stroke="{c}" stroke-width="{w}" {extra}/>')


def path(d, f="none", extra=""):
    put(f'<path d="{d}" fill="{f}" {extra}/>')


def mix(a, b, t):
    a, b = ([int(c[i:i + 2], 16) for i in (1, 3, 5)] for c in (a, b))
    return "#" + "".join(f"{round(p + (q - p) * t):02x}" for p, q in zip(a, b))


def ridge(y0, amp, f, seed, x0=-20, x1=W + 20, step=26, tilt=0.0):
    r = random.Random(seed)
    k = [(r.uniform(.002, .012), r.uniform(0, 6.3), r.uniform(.3, 1)) for _ in range(7)]
    s = sum(q[2] for q in k)
    nace = lambda x: min(1, max(0, (x - x0) / 320)) ** .8   # sube poco a poco desde el horizonte
    p = [(x, (HZ - 10) * (1 - nace(x)) + nace(x) * (y0 + tilt * (x - x0) - amp * sum(a * math.sin(w * x + b) for w, b, a in k) / s - r.uniform(0, amp * .10))) for x in range(x0, x1 + step, step)]
    poly([(x0, H)] + p + [(x1, H)], f)
    return p


put(f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {W} {H}" width="{W}" height="{H}"><defs>')
put('''<linearGradient id="cielo" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#1b1740"/><stop offset=".22" stop-color="#4a2466"/><stop offset=".42" stop-color="#b03a6a"/><stop offset=".58" stop-color="#f0704a"/><stop offset=".70" stop-color="#ffb35a"/><stop offset=".8" stop-color="#ffdc94"/></linearGradient>
<radialGradient id="sol" cx=".5" cy=".5" r=".5"><stop offset="0" stop-color="#fff6d8"/><stop offset=".25" stop-color="#ffe6a0" stop-opacity=".95"/><stop offset=".5" stop-color="#ffb65e" stop-opacity=".45"/><stop offset="1" stop-color="#ff8a4a" stop-opacity="0"/></radialGradient>
<linearGradient id="mar" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#ffb877"/><stop offset=".25" stop-color="#d9707a"/><stop offset="1" stop-color="#2c2f63"/></linearGradient>
<linearGradient id="acantilado" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#8f6f4c"/><stop offset=".5" stop-color="#6b4f45"/><stop offset="1" stop-color="#3d2f3f"/></linearGradient>
<linearGradient id="pista" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#6c4a5c"/><stop offset=".35" stop-color="#3a3148"/><stop offset="1" stop-color="#16152a"/></linearGradient>
<linearGradient id="vidrio" x1="0" y1="0" x2="1" y2="1"><stop offset="0" stop-color="#8fb0d6"/><stop offset=".5" stop-color="#4d5f92"/><stop offset="1" stop-color="#2b2f5c"/></linearGradient>
<linearGradient id="vidrio2" x1="1" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#ffc48a"/><stop offset=".35" stop-color="#b0698a"/><stop offset="1" stop-color="#3a2f62"/></linearGradient>
<linearGradient id="bruma" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#ffb066" stop-opacity="0"/><stop offset=".6" stop-color="#ff9a62" stop-opacity=".55"/><stop offset="1" stop-color="#c85c6e" stop-opacity=".1"/></linearGradient>
<linearGradient id="abajo" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#0c0a1c" stop-opacity="0"/><stop offset="1" stop-color="#0c0a1c" stop-opacity=".75"/></linearGradient>
<linearGradient id="arriba" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#0d0a22" stop-opacity=".72"/><stop offset="1" stop-color="#0d0a22" stop-opacity="0"/></linearGradient>
<filter id="b2" x="-150%" y="-150%" width="400%" height="400%"><feGaussianBlur stdDeviation="2"/></filter><filter id="b5" x="-150%" y="-150%" width="400%" height="400%"><feGaussianBlur stdDeviation="5"/></filter><filter id="b14" x="-150%" y="-150%" width="400%" height="400%"><feGaussianBlur stdDeviation="14"/></filter><filter id="b40" x="-150%" y="-150%" width="400%" height="400%"><feGaussianBlur stdDeviation="34"/></filter>
<filter id="grano" x="0" y="0" width="100%" height="100%"><feTurbulence type="fractalNoise" baseFrequency=".8" numOctaves="2" seed="4"/><feColorMatrix values="0 0 0 0 .5  0 0 0 0 .45  0 0 0 0 .5  0 0 0 .55 -.12"/></filter></defs>''')
# ---- Cielo ----------------------------------------------------------------------------------------------------------------------------------------------
rect(0, 0, W, H, "url(#cielo)")
SX, SY = 905, 470
put(f'<circle cx="{SX}" cy="{SY}" r="520" fill="url(#sol)" opacity=".75"/><circle cx="{SX}" cy="{SY}" r="86" fill="#fff3cf" opacity=".95"/>')
for k in range(34):                                  # nubes alargadas, encendidas por debajo
    x, y = R.uniform(-100, W), R.uniform(60, 420)
    w, h = R.uniform(140, 520), R.uniform(5, 20)
    t = (y - 60) / 360
    put(f'<ellipse cx="{x:.0f}" cy="{y:.0f}" rx="{w:.0f}" ry="{h:.0f}" fill="{mix("#3b2460", "#ff9a62", t)}" opacity="{R.uniform(.12, .34):.2f}" filter="url(#b5)"/>')
    put(f'<ellipse cx="{x + R.uniform(-60, 60):.0f}" cy="{y + h * .8:.0f}" rx="{w * .7:.0f}" ry="{h * .3:.0f}" fill="{mix("#c9557c", "#ffdf9c", t)}" opacity="{R.uniform(.2, .5):.2f}" filter="url(#b2)"/>')
for k in range(60):
    put(f'<circle cx="{R.uniform(0, W):.0f}" cy="{R.uniform(0, 170):.0f}" r="{R.uniform(.5, 1.3):.1f}" fill="#fff" opacity="{R.uniform(.2, .7):.2f}"/>')
# ---- Andes -----------------------------------------------------------------------------------------------------------------------------------------------
ridge(450, 78, "#a4506f", 5, x0=430, tilt=-.045)
ridge(490, 66, "#8a4268", 9, x0=560, tilt=-.05)
p = ridge(530, 58, "#6b3560", 12, x0=700, tilt=-.07)
rect(0, 380, W, 220, "url(#bruma)")
# ---- Mar, del Callao a la Costa Verde -----------------------------------------------------------------------------------------------------------------------
rect(0, HZ - 24, 660, 360, "url(#mar)")
for k in range(150):
    y = HZ - 22 + (k / 150) ** 1.6 * 220
    w = 6 + (y - HZ + 24) * .5
    x = R.uniform(-20, 620)
    line(x, y, x + w * R.uniform(.5, 2), y, R.choice(["#ffe2ae", "#ffc690", "#f59a86"]), .8 + (y - HZ + 24) * .012, f'opacity="{R.uniform(.25, .8):.2f}"')
# Isla San Lorenzo
poly([(40, HZ - 24), (90, HZ - 50), (150, HZ - 62), (215, HZ - 48), (290, HZ - 40), (350, HZ - 24)], "#8f4a6c", 'opacity=".8"')


# ---- Callao -----------------------------------------------------------------------------------------------------------------------------------------------
def crane(x, y, s, c):
    for a in (0, 30):
        line(x + a * s, y, x + a * s, y - 92 * s, c, 4.2 * s)
    line(x, y - 40 * s, x + 30 * s, y - 40 * s, c, 3 * s), line(x, y, x + 30 * s, y - 40 * s, c, 1.6 * s), line(x + 30 * s, y, x, y - 40 * s, c, 1.6 * s)
    line(x - 62 * s, y - 92 * s, x + 62 * s, y - 92 * s, c, 5 * s)
    line(x + 14 * s, y - 92 * s, x + 14 * s, y - 132 * s, c, 4 * s)
    line(x + 14 * s, y - 132 * s, x - 60 * s, y - 92 * s, c, 1.5 * s), line(x + 14 * s, y - 132 * s, x + 60 * s, y - 92 * s, c, 1.5 * s)
    line(x - 40 * s, y - 92 * s, x - 40 * s, y - 50 * s, c, 1.2 * s), rect(x - 50 * s, y - 52 * s, 20 * s, 8 * s, "#e0762e")


rect(0, HZ + 4, 250, 20, "#3b2b4a")
for x, s, c in ((34, 1.15, "#3a2c56"), (112, 1.25, "#43305c"), (196, 1.05, "#4c3560")):
    crane(x, HZ + 8, s, c)
bx, by = 60, HZ + 62                                  # portacontenedores
poly([(bx - 50, by - 24), (bx + 250, by - 24), (bx + 226, by + 14), (bx - 34, by + 14)], "#2a2346")
poly([(bx - 46, by - 10), (bx + 241, by - 10), (bx + 226, by + 14), (bx - 34, by + 14)], "#7c2f45")
for i in range(15):
    for j in range(R.choice([2, 3, 3, 4])):
        c = R.choice(["#c8553d", "#2f7f8f", "#e0a03c", "#4a5fa0", "#b8b0a8", "#7a3f5c", "#3f8a62"])
        rect(bx - 40 + i * 15.4, by - 35 - j * 11, 14.4, 10, c), rect(bx - 40 + i * 15.4, by - 35 - j * 11, 14.4, 2.2, "#ffd9a0", 'opacity=".35"')
rect(bx + 198, by - 82, 26, 58, "#e8dccb"), rect(bx + 194, by - 88, 36, 9, "#f6ead6"), rect(bx + 200, by - 78, 22, 5, "#3a3358"), rect(bx + 204, by - 106, 10, 18, "#c8553d")
for k in range(5):
    line(bx - 60 - k * 9, by + 16 + k * 3, bx + 240 + k * 9, by + 16 + k * 3, "#ffd2a0", 1, 'opacity=".3"')

# ---- San Isidro ---------------------------------------------------------------------------------------------------------------------------------------------


def ventanas(x, y, w, h, nx, ny, on=.45, c=("#ffe3a0", "#ffd07a", "#fff3cf"), off="#2a2a54", a=.9):
    gx, gy = w / nx, h / ny
    for i in range(nx):
        for j in range(ny):
            if R.random() < on:
                rect(x + i * gx + gx * .18, y + j * gy + gy * .2, gx * .64, gy * .55, R.choice(c), f'opacity="{R.uniform(.45, 1) * a:.2f}"')
            elif R.random() < .5:
                rect(x + i * gx + gx * .18, y + j * gy + gy * .2, gx * .64, gy * .55, off, 'opacity=".35"')


def torre(x, w, top, base, f, nx, ny, luz=.42, remate=None):
    if remate == "curva":
        path(f"M{x},{base} L{x},{top + 40} Q{x + w * .1},{top} {x + w},{top - 12} L{x + w},{base} Z", f)
    elif remate == "cuna":
        poly([(x, base), (x - 7, top + 34), (x + w * .6, top), (x + w, top + 18), (x + w, base)], f)
    else:
        rect(x, top, w, base - top, f)
    ventanas(x + 2, top + 44 if remate else top + 8, w - 4, base - top - 48, nx, ny, luz)
    poly([(x + w, top + (18 if remate == "cuna" else -12 if remate == "curva" else 0)), (x + w + w * .16, top + 16), (x + w + w * .16, base), (x + w, base)], "#1d1a3e", 'opacity=".75"')
    if remate is None and R.random() < .6:
        line(x + w / 2, top, x + w / 2, top - R.uniform(16, 40), "#2b244c", 2), put(f'<circle cx="{x + w / 2:.0f}" cy="{top - 18:.0f}" r="2.4" fill="#ff5a4a"/>')


B0 = 640
for k in range(26):                                  # fondo de edificios bajos y medios, de Magdalena a La Victoria
    x = 610 + k * 24 + R.uniform(-8, 8)
    w, h = R.uniform(20, 40), R.uniform(40, 120)
    f = mix("#7c4472", "#54346a", R.random())
    rect(x, B0 - 30 - h, w, h + 60, f), ventanas(x + 2, B0 - 26 - h, w - 4, h, max(2, int(w / 7)), max(3, int(h / 9)), .35, a=.7)
torre(742, 52, 344, B0, "url(#vidrio2)", 6, 26, .40)
torre(806, 62, 312, B0, "url(#vidrio)", 7, 33, .38, "curva")
torre(884, 46, 372, B0, "#4a3a74", 5, 22, .5)
torre(940, 70, 290, B0, "url(#vidrio)", 8, 36, .36, "cuna")
torre(1026, 50, 336, B0, "url(#vidrio2)", 6, 28, .44)
torre(1088, 58, 388, B0, "#3f3468", 7, 22, .46)
torre(694, 42, 420, B0, "#513a70", 5, 18, .5)

# ---- Cerro San Cristobal y las laderas ---------------------------------------------------------------------------------------------------------------------
cerro = [(1060, 660), (1100, 560), (1150, 486), (1196, 430), (1236, 398), (1262, 388), (1292, 404), (1330, 446), (1390, 480), (1450, 470), (1510, 420), (1560, 372), (1620, 330), (1620, 900), (1060, 900)]
poly(cerro, "#5a3550")
poly([(1262, 388), (1292, 404), (1330, 446), (1390, 480), (1330, 640), (1240, 660), (1250, 500)], "#6f4354", 'opacity=".7"')


def alto_cerro(x):
    for (a, b), (c, d) in zip(cerro, cerro[1:]):
        if a <= x <= c and c > a:
            return b + (d - b) * (x - a) / (c - a)
    return 660


put('<circle cx="1262" cy="352" r="46" fill="#ffe9b0" opacity=".35" filter="url(#b14)"/>')
rect(1258.6, 326, 6.8, 64, "#fff3d2"), rect(1243, 342, 38, 6.4, "#fff3d2")
PINT = ["#d9704a", "#e39a4c", "#5fa39a", "#c9566a", "#7f9fc4", "#d8b25a", "#9c6fae", "#6fae7a", "#cf8f70", "#b85f3e", "#a9553c", "#b0603f", "#9d4f3a"]


def casa(x, y, s, luz=.5, d=None):
    """Una casa de ladera: dos caras y techo, con fierros, tanque o ropa tendida."""
    w, h, k = R.uniform(20, 34) * s, R.uniform(15, 30) * s, 7 * s
    c = R.choice(PINT)
    c = mix(c, "#3c2450", d if d is not None else .25)
    rect(x, y - h, w, h, c)
    poly([(x + w, y - h), (x + w + k, y - h - k * .6), (x + w + k, y - k * .6), (x + w, y)], mix(c, "#1a1230", .5))
    poly([(x, y - h), (x + k, y - h - k * .6), (x + w + k, y - h - k * .6), (x + w, y - h)], mix(c, "#ffc890", .42))
    n = 2 if w > 25 * s else 1
    for i in range(n):
        for j in range(2 if h > 21 * s else 1):
            a, b = x + w * (.16 + i * .44), y - h + h * (.18 + j * .44)
            l = R.random() < luz
            rect(a, b, w * .24, h * .24, "#ffdf8c" if l else "#241a3a", "" if l else 'opacity=".8"')
    q = R.random()
    if q < .25:
        rect(x + w * .55, y - h - k * .6 - 7 * s, 6 * s, 7 * s, "#3a5f9a")
    elif q < .5:
        for a in (.08, .5, .92):
            line(x + w * a, y - h, x + w * a, y - h - 7 * s, "#2a1c34", .9 * s)
    elif q < .58:
        for i in range(4):
            rect(x + 3 * s + i * 5 * s, y - h - k * .6 - 5 * s, 3.6 * s, 4.6 * s, R.choice(["#e8e0d0", "#d85a5a", "#5a9ad8", "#e8c35a"]))


for j in range(25):                                  # de arriba abajo: cada hilera tapa los pies de la anterior
    y = 405 + j * 13.5
    s = .50 + j * .030
    x = 1075 + R.uniform(0, 20)
    while x < W + 10:
        if y > alto_cerro(x + 10) + 16 and not (1212 < x < 1312 and y < 462) and R.random() < .92:
            casa(x, y + R.uniform(-4, 4), s, .42, max(.06, .42 - j * .016))
        x += R.uniform(24, 36) * s + 3

# ---- Costa Verde: el acantilado, Miraflores arriba y la playa abajo -------------------------------------------------------------------------------------------
ac = [(250, 900), (268, 812), (300, 742), (352, 690), (398, 652), (452, 622), (520, 598), (610, 590), (672, 592), (690, 900)]
poly(ac, "url(#acantilado)")
for k in range(70):
    x = R.uniform(290, 740)
    y0 = 592 + max(0, (520 - x)) * .42
    y = y0 + R.uniform(4, 120)
    line(x, y, x - R.uniform(4, 14), y + R.uniform(18, 60), R.choice(["#4c3a40", "#a58560", "#57704a", "#3c5a44"]), R.uniform(1, 3.2), 'opacity=".55"')
path("M250,900 Q262,800 330,742 T470,690 L640,700 L640,900 Z", "#3a3048", 'opacity=".55"')
path("M236,900 Q250,812 318,760 Q370,720 470,712", "none", 'stroke="#ffe0b0" stroke-width="5" opacity=".7" filter="url(#b2)"')   # espuma
path("M262,900 Q280,820 346,776 Q400,742 520,734", "none", 'stroke="#4b3f58" stroke-width="16"')                              # el circuito de playas
for k in range(13):
    t = k / 13
    put(f'<circle cx="{268 + t * 245:.0f}" cy="{884 - 152 * t ** .55:.0f}" r="{3.4 - t * 1.6:.1f}" fill="{"#fff0c0" if k % 2 else "#ff5a4a"}"/>')
for x, w, h in ((420, 26, 92), (452, 30, 128), (488, 24, 104), (520, 34, 146), (560, 28, 118), (594, 36, 158), (636, 28, 110)):   # torres del malecon
    y = 612 - max(0, 540 - x) * .18 + 14
    f = mix("#d9b294", "#8f6484", R.random())
    rect(x, y - h, w, h, f), ventanas(x + 2, y - h + 5, w - 4, h - 8, 4, int(h / 9), .5), poly([(x + w, y - h), (x + w + 6, y - h + 6), (x + w + 6, y), (x + w, y)], "#3a2850", 'opacity=".8"')
fx, fy = 426, 650                                     # el faro de la Marina
poly([(fx - 8, fy), (fx - 5, fy - 74), (fx + 5, fy - 74), (fx + 8, fy)], "#f4ead8")
for a in (.16, .46, .76):
    y = fy - 74 * a
    poly([(fx - 8 + 3 * a, y), (fx - 8 + 3 * (a + .15), y - 11), (fx + 8 - 3 * (a + .15), y - 11), (fx + 8 - 3 * a, y)], "#3a4c8a")
rect(fx - 7, fy - 80, 14, 6, "#2b2346"), rect(fx - 4, fy - 90, 8, 10, "#fff2bf"), poly([(fx - 6, fy - 90), (fx, fy - 98), (fx + 6, fy - 90)], "#b8433a")
poly([(fx, fy - 86), (60, fy - 150), (60, fy - 110)], "#fff2bf", 'opacity=".20"')
for x, y, s, c in ((250, 430, 1.1, "#ff6a4a"), (330, 360, .8, "#5ac8c0"), (176, 486, .7, "#ffd25a")):                             # parapentes
    path(f"M{x - 34 * s},{y} Q{x},{y - 30 * s} {x + 34 * s},{y} Q{x},{y - 13 * s} {x - 34 * s},{y} Z", c)
    for a in (-28, -10, 10, 28):
        line(x + a * s, y - 4 * s, x, y + 34 * s, "#2a1f3a", .7)
    put(f'<circle cx="{x}" cy="{y + 36 * s:.0f}" r="{3.2 * s:.1f}" fill="#1c1530"/>')
# Barranco: el Puente de los Suspiros sobre la bajada
px, py = 560, 706
poly([(px - 74, 800), (px - 70, py - 4), (px - 46, py - 14), (px - 44, 800)], "#b0533f"), poly([(px + 52, 800), (px + 50, py - 14), (px + 86, py - 2), (px + 92, 800)], "#c9803f")
ventanas(px + 56, py + 6, 28, 50, 2, 3, .9), ventanas(px - 70, py + 10, 22, 50, 2, 3, .9)
path(f"M{px - 48},{py + 16} Q{px},{py - 10} {px + 54},{py + 16} L{px + 54},{py + 24} Q{px},{py} {px - 48},{py + 24} Z", "#6a3a2c")
for k in range(13):
    t = k / 12
    x = px - 48 + 102 * t
    y = py + 18 - 4 * 13 * t * (1 - t)
    line(x, y, x, y - 15, "#e8d6b8", 1.8)
path(f"M{px - 48},{py + 1} Q{px},{py - 24} {px + 54},{py + 1}", "none", 'stroke="#f2e4c8" stroke-width="2.6"')
for k in range(80):                                  # buganvillas
    put(f'<circle cx="{px - 62 + R.gauss(0, 15):.0f}" cy="{py + 2 + R.gauss(0, 12):.0f}" r="{R.uniform(1.6, 4):.1f}" fill="{R.choice(["#e0457e", "#f26a9a", "#b8326a", "#4f7a46"])}"/>')

rect(640, 628, 470, 150, "#47294f")                  # el Damero: techos y arboles de la Plaza
for k in range(30):
    x = 646 + k * 15.4
    rect(x, 640 + R.uniform(-22, 20), R.uniform(16, 30), 110, mix("#8a5468", "#5c3a62", R.random()))
for k in range(26):
    put(f'<circle cx="{R.uniform(640, 700):.0f}" cy="{R.uniform(742, 764):.0f}" r="{R.uniform(6, 13):.0f}" fill="{R.choice(["#2f4a44", "#3c5a46", "#26393f"])}"/>')

# ---- Centro Historico ----------------------------------------------------------------------------------------------------------------------------------------
cx, cb = 742, 742                                     # catedral
OC, OS = "#eebb6a", "#a8683f"
rect(cx - 62, cb - 100, 124, 100, OC), rect(cx - 62, cb - 104, 124, 7, "#ffe0a4"), rect(cx - 62, cb - 58, 124, 4, "#c98a4c")
poly([(cx - 24, cb - 104), (cx, cb - 128), (cx + 24, cb - 104)], "#ffd890")
for s in (-1, 1):
    x = cx + s * 78 - 21
    rect(x, cb - 148, 42, 148, mix(OC, "#fff0cc", .12)), rect(x + 32, cb - 148, 10, 148, OS, 'opacity=".55"')
    for y in (cb - 148, cb - 102, cb - 56):
        rect(x - 3, y, 48, 5, "#ffe6b4")
    rect(x + 5, cb - 190, 32, 42, OC), rect(x + 2, cb - 192, 38, 5, "#ffe6b4"), rect(x + 14, cb - 182, 14, 28, "#3d2440"), put(f'<ellipse cx="{x + 21}" cy="{cb - 192}" rx="15" ry="13" fill="#c88a4e"/>')
    line(x + 21, cb - 204, x + 21, cb - 222, "#5a3430", 2.4), line(x + 16, cb - 216, x + 26, cb - 216, "#5a3430", 2.4)
    path(f"M{x + 11},{cb - 112} q10,-16 20,0 v8 h-20 z", "#4a2c44"), path(f"M{x + 11},{cb - 62} q10,-16 20,0 v8 h-20 z", "#4a2c44")
path(f"M{cx - 15},{cb} v-36 q15,-22 30,0 v36 z", "#4a2836"), path(f"M{cx - 9},{cb} v-30 q9,-14 18,0 v30 z", "#ffcf7a")
for s in (-42, 42):
    path(f"M{cx + s - 9},{cb} v-24 q9,-14 18,0 v24 z", "#4a2836")
put(f'<circle cx="{cx}" cy="{cb - 78}" r="9" fill="#ffe7ac"/>')
mx, mb = 884, 752                                     # casona de balcones de cajon
rect(mx - 36, mb - 112, 214, 112, "#e2913f"), rect(mx - 40, mb - 118, 222, 8, "#ffd9a0"), rect(mx - 36, mb - 58, 214, 4, "#ffd9a0"), rect(mx + 158, mb - 112, 20, 112, "#8f4f34", 'opacity=".5"')
for k in range(3):
    x = mx - 22 + k * 66
    rect(x, mb - 104, 50, 40, "#4c2a24"), rect(x - 3, mb - 106, 56, 5, "#6b3d30"), rect(x - 3, mb - 66, 56, 6, "#6b3d30")
    for i in range(5):
        rect(x + 3 + i * 9.4, mb - 98, 6.6, 16, "#ffcf74" if R.random() < .7 else "#2c1a24"), rect(x + 3 + i * 9.4, mb - 79, 6.6, 11, "#7a4a36")
    path(f"M{x + 12},{mb} v-36 q13,-16 26,0 v36 z", "#3a2028")
    rect(x + 17, mb - 30, 16, 30, "#ffbf66", 'opacity=".75"')

# ---- La Linea 1, del centro hacia las laderas ---------------------------------------------------------------------------------------------------------------------
vy = lambda x: 690 - (x - 1000) * .055
poly([(1000, vy(1000)), (W + 10, vy(W + 10)), (W + 10, vy(W + 10) + 20), (1000, vy(1000) + 13)], "#8b8296")
poly([(1000, vy(1000)), (W + 10, vy(W + 10)), (W + 10, vy(W + 10) + 5), (1000, vy(1000) + 4)], "#e0cdbe")
for x in range(1034, W + 40, 74):
    poly([(x - 7, vy(x) + 14), (x + 7, vy(x) + 14), (x + 5, 800), (x - 5, 800)], "#6b6078"), poly([(x - 17, vy(x) + 13), (x + 17, vy(x) + 13), (x + 7, vy(x) + 25), (x - 7, vy(x) + 25)], "#7c7188")
for k in range(5):
    x0, x1 = 1130 + k * 84, 1130 + k * 84 + 81
    a, b = vy(x0) - 2, vy(x1) - 2
    poly([(x0, a), (x1, b), (x1, b - 33), (x0, a - 32)], "#f4f1ea"), poly([(x0, a), (x1, b), (x1, b - 9), (x0, a - 9)], "#2fa866")
    poly([(x0 + 4, a - 14), (x1 - 3, b - 14), (x1 - 3, b - 27), (x0 + 4, a - 26)], "#2c2a4a")
    for i in range(6):
        u = x0 + 7 + i * 12.2
        poly([(u, vy(u) - 17), (u + 9, vy(u) - 17), (u + 9, vy(u) - 27), (u, vy(u) - 27)], "#ffe7a8")
poly([(1130, vy(1130) - 2), (1118, vy(1118) - 4), (1122, vy(1122) - 24), (1130, vy(1130) - 34)], "#dcd6cc"), put(f'<circle cx="1120" cy="{vy(1120) - 10:.0f}" r="4" fill="#fff6d0"/><circle cx="1112" cy="{vy(1120) - 9:.0f}" r="22" fill="#fff0b8" opacity=".5" filter="url(#b5)"/>')

# ---- La via y su trafico ----------------------------------------------------------------------------------------------------------------------------------------
VX, VY = 812, 742                                     # punto de fuga
poly([(VX - 210, VY + 18), (VX + 420, VY + 18), (W + 200, H), (120, H)], "#2c2440")
poly([(VX - 26, VY), (VX + 26, VY), (1420, H), (260, H)], "url(#pista)")
Q = lambda u, t: (VX + (u - VX) * t, VY + (H - VY) * t)    # u: donde corta el borde de abajo
for u in (260, 1420):
    poly([Q(u - 9, .02), Q(u + 9, .02), (u + 12, H), (u - 12, H)], "#ffd9a8", 'opacity=".85"')
for u in (548, 1132):
    for k in range(9):
        t0, t1 = .05 + .95 * (k / 9) ** 1.9, .05 + .95 * ((k + .5) / 9) ** 1.9
        poly([Q(u - 6, t0), Q(u + 6, t0), Q(u + 6, t1), Q(u - 6, t1)], "#f6e6cf", 'opacity=".8"')
for u in (832, 848):
    poly([Q(u - 4, .02), Q(u + 4, .02), (u + 4, H), (u - 4, H)], "#ffc24a")
for u, c, n in ((330, "#fff0c0", 9), (460, "#ffe6a8", 9), (640, "#fff4d0", 8), (960, "#ff4a3a", 9), (1090, "#ff6a4a", 8), (1260, "#ff3f36", 9)):   # estelas de luz
    for k in range(n):
        v = u + R.uniform(-34, 34)
        t0 = R.uniform(.03, .3)
        t1 = min(1, t0 + R.uniform(.25, .7))
        (a, b), (d, e) = Q(v, t0), Q(v, t1)
        line(a, b, d, e, c, R.uniform(1, 2.6), f'opacity="{R.uniform(.25, .65):.2f}" stroke-linecap="round"')


def sombra(x, y, w):
    put(f'<ellipse cx="{x:.0f}" cy="{y:.0f}" rx="{w:.0f}" ry="{w * .12:.0f}" fill="#07060f" opacity=".65" filter="url(#b2)"/>')


def auto(x, y, s, c):                                # de espaldas
    sombra(x, y, 64 * s)
    path(f"M{x - 54 * s},{y - 6 * s} L{x - 56 * s},{y - 34 * s} Q{x - 54 * s},{y - 44 * s} {x - 42 * s},{y - 46 * s} L{x - 32 * s},{y - 70 * s} Q{x - 29 * s},{y - 75 * s} {x - 22 * s},{y - 75 * s} L{x + 22 * s},{y - 75 * s} Q{x + 29 * s},{y - 75 * s} {x + 32 * s},{y - 70 * s} L{x + 42 * s},{y - 46 * s} Q{x + 54 * s},{y - 44 * s} {x + 56 * s},{y - 34 * s} L{x + 54 * s},{y - 6 * s} Z", c)
    path(f"M{x - 35 * s},{y - 47 * s} L{x - 27 * s},{y - 68 * s} L{x + 27 * s},{y - 68 * s} L{x + 35 * s},{y - 47 * s} Z", "#1a1a34"), path(f"M{x - 20 * s},{y - 68 * s} L{x + 4 * s},{y - 68 * s} L{x - 10 * s},{y - 47 * s} L{x - 33 * s},{y - 47 * s} Z", "#ffb27a", 'opacity=".45"')
    rect(x - 54 * s, y - 40 * s, 108 * s, 3 * s, "#ffe0b8", 'opacity=".55"')
    for k in (-1, 1):
        rect(x + k * 41 * s - 11 * s, y - 34 * s, 22 * s, 9 * s, "#ff3a30"), rect(x + k * 41 * s - 11 * s, y - 34 * s, 22 * s, 3 * s, "#ffb0a0")
        put(f'<ellipse cx="{x + k * 41 * s:.0f}" cy="{y - 29 * s:.0f}" rx="{26 * s:.0f}" ry="{16 * s:.0f}" fill="#ff4a38" opacity=".35" filter="url(#b5)"/>')
        rect(x + k * 42 * s - 9 * s, y - 10 * s, 18 * s, 13 * s, "#0c0b16")
    rect(x - 15 * s, y - 24 * s, 30 * s, 9 * s, "#f0e8d8"), rect(x - 50 * s, y - 14 * s, 100 * s, 6 * s, "#14122a")


def moto(x, y, s):                                    # mototaxi
    sombra(x, y, 44 * s)
    path(f"M{x - 36 * s},{y - 10 * s} L{x - 38 * s},{y - 66 * s} Q{x - 36 * s},{y - 84 * s} {x},{y - 86 * s} Q{x + 36 * s},{y - 84 * s} {x + 38 * s},{y - 66 * s} L{x + 36 * s},{y - 10 * s} Z", "#d8402f")
    rect(x - 27 * s, y - 72 * s, 54 * s, 26 * s, "#1c1a34"), path(f"M{x - 24 * s},{y - 72 * s} h20 l-10,{26 * s:.0f} h-14 z", "#ffb27a", 'opacity=".4"')
    rect(x - 36 * s, y - 42 * s, 72 * s, 6 * s, "#ffd25a"), rect(x - 20 * s, y - 32 * s, 40 * s, 13 * s, "#f6ead2")
    for k in (-1, 1):
        rect(x + k * 29 * s - 5 * s, y - 32 * s, 10 * s, 10 * s, "#ff4a38"), rect(x + k * 30 * s - 7 * s, y - 14 * s, 14 * s, 16 * s, "#0c0b16")


def bus(x, y, s):                                     # de frente, por el otro sentido
    sombra(x, y, 66 * s)
    path(f"M{x - 52 * s},{y - 8 * s} L{x - 54 * s},{y - 128 * s} Q{x - 52 * s},{y - 142 * s} {x - 38 * s},{y - 143 * s} L{x + 38 * s},{y - 143 * s} Q{x + 52 * s},{y - 142 * s} {x + 54 * s},{y - 128 * s} L{x + 52 * s},{y - 8 * s} Z", "#2f6fc0")
    rect(x - 46 * s, y - 122 * s, 92 * s, 56 * s, "#1a1b38"), path(f"M{x - 40 * s},{y - 122 * s} h{44 * s:.0f} l{-26 * s:.0f},{56 * s:.0f} h{-18 * s:.0f} z", "#ffc08a", 'opacity=".35"')
    rect(x - 38 * s, y - 138 * s, 76 * s, 12 * s, "#171530"), rect(x - 32 * s, y - 135 * s, 64 * s, 6 * s, "#ffb63a"), rect(x - 53 * s, y - 54 * s, 106 * s, 7 * s, "#f4efe4"), rect(x - 16 * s, y - 32 * s, 32 * s, 9 * s, "#f0e8d8")
    for k in (-1, 1):
        put(f'<circle cx="{x + k * 37 * s:.0f}" cy="{y - 30 * s:.0f}" r="{8 * s:.1f}" fill="#fff6d2"/><circle cx="{x + k * 37 * s:.0f}" cy="{y - 30 * s:.0f}" r="{34 * s:.0f}" fill="#fff0bc" opacity=".5" filter="url(#b5)"/>')


auto(*Q(700, .16), .17, "#c9c2d0"), auto(*Q(930, .20), .2, "#4a6a9a"), auto(*Q(1120, .30), .32, "#a83a44")
bus(*Q(560, .42), .46)
moto(*Q(1290, .55), .62)
auto(*Q(968, .80), 1.0, "#e0a22c")
auto(*Q(1240, .99), 1.3, "#7a2f52")
# ---- Palmeras y postes -----------------------------------------------------------------------------------------------------------------------------------------------


def palmera(x, y, s, c="#1b1430"):
    path(f"M{x - 5 * s},{y} Q{x + 4 * s},{y - 110 * s} {x + 10 * s},{y - 205 * s} L{x + 17 * s},{y - 205 * s} Q{x + 12 * s},{y - 100 * s} {x + 8 * s},{y} Z", c)
    hx, hy = x + 13 * s, y - 206 * s
    for k in range(15):
        a = -math.pi * (k / 14) + R.uniform(-.1, .1)
        L = R.uniform(70, 96) * s
        ex, ey = hx + math.cos(a) * L, hy + math.sin(a) * L * .6 + 34 * s
        mx_, my_ = hx + math.cos(a) * L * .55, hy + math.sin(a) * L * .82 - 4 * s
        path(f"M{hx:.0f},{hy:.0f} Q{mx_:.0f},{my_ - 7 * s:.0f} {ex:.0f},{ey:.0f} Q{mx_:.0f},{my_ + 9 * s:.0f} {hx:.0f},{hy + 5 * s:.0f} Z", c)
        for i in range(1, 8):
            t = i / 8
            bx_, by_ = (1 - t) ** 2 * hx + 2 * t * (1 - t) * mx_ + t * t * ex, (1 - t) ** 2 * hy + 2 * t * (1 - t) * my_ + t * t * ey
            line(bx_, by_, bx_ + math.cos(a) * 8 * s, by_ + 15 * s, c, 2 * s)


for x, t, s in ((300, .55, .66), (1420, .34, .44), (1500, .60, .72)):
    palmera(Q(x, t)[0] + (-40 if x < VX else 40) * s, Q(x, t)[1], s, "#2a1b3c")
palmera(96, 905, 1.55, "#120d22"), palmera(1528, 912, 1.5, "#120d22")
for u, t in ((150, .42), (1540, .24), (1540, .46)):   # postes de luz
    (x, y), s = Q(u, t), t
    d = 1 if u < VX else -1
    line(x, y, x, y - 250 * s, "#2b2140", 5 * s), line(x, y - 250 * s, x + d * 60 * s, y - 262 * s, "#2b2140", 4 * s)
    put(f'<circle cx="{x + d * 60 * s:.0f}" cy="{y - 260 * s:.0f}" r="{5 * s + 1:.1f}" fill="#fff2c4"/><circle cx="{x + d * 60 * s:.0f}" cy="{y - 256 * s:.0f}" r="{44 * s:.0f}" fill="#ffd98a" opacity=".4" filter="url(#b5)"/>')
for k in range(9):                                    # gallinazos y gaviotas
    x, y, s = R.uniform(420, 1180), R.uniform(210, 330), R.uniform(.5, 1.2)
    path(f"M{x - 12 * s:.0f},{y - 4 * s:.0f} Q{x - 5 * s:.0f},{y - 8 * s:.0f} {x:.0f},{y:.0f} Q{x + 5 * s:.0f},{y - 8 * s:.0f} {x + 12 * s:.0f},{y - 4 * s:.0f}", "none", f'stroke="#1d1432" stroke-width="{2.2 * s:.1f}" stroke-linecap="round"')
# ---- Luz final -------------------------------------------------------------------------------------------------------------------------------------------------------
put(f'<circle cx="{SX}" cy="{SY}" r="420" fill="url(#sol)" opacity=".28" style="mix-blend-mode:screen"/>')
rect(0, 560, W, 120, "#ff9a5a", 'opacity=".10" filter="url(#b14)"')
rect(0, 0, W, 330, "url(#arriba)"), rect(0, 640, W, 260, "url(#abajo)")
rect(0, 0, W, H, "#808080", 'filter="url(#grano)" opacity=".16" style="mix-blend-mode:overlay"')
put("</svg>")
open(sys.argv[1], "w", encoding="utf8").write("\n".join(o))
