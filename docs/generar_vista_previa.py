"""Genera docs/vista-previa.png (tarjeta 1280x640 para GitHub / redes).

Uso:  python docs/generar_vista_previa.py
Requiere Pillow (pip install pillow) y las fuentes de Windows.
"""
from PIL import Image, ImageDraw, ImageFont

W, H = 1280, 640
BG1 = (10, 14, 20)
BG2 = (18, 26, 36)

F_BOLD = "C:/Windows/Fonts/segoeuib.ttf"
F_REG = "C:/Windows/Fonts/segoeui.ttf"
F_MONO = "C:/Windows/Fonts/consola.ttf"


def font(path, size):
    return ImageFont.truetype(path, size)


def rounded(draw, box, radius, fill, outline=None, width=1):
    draw.rounded_rectangle(box, radius=radius, fill=fill, outline=outline, width=width)


img = Image.new("RGB", (W, H), BG1)
d = ImageDraw.Draw(img)

# Fondo con degradado vertical suave
for y in range(H):
    t = y / (H - 1)
    c = tuple(int(BG1[i] + (BG2[i] - BG1[i]) * t) for i in range(3))
    d.line([(0, y), (W, y)], fill=c)

# Rejilla tenue de pines (decorativa)
for x in range(0, W, 32):
    d.line([(x, 0), (x, H)], fill=(22, 30, 41), width=1)
for y in range(0, H, 32):
    d.line([(0, y), (W, y)], fill=(20, 27, 37), width=1)

# Titulo
d.text((64, 48), "emumcu", font=font(F_BOLD, 92), fill=(235, 244, 255))
d.text((68, 158), "Emuladores de microcontroladores en C++ / SDL3 para Windows",
       font=font(F_REG, 28), fill=(140, 200, 235))
d.text((68, 196), "Carga el firmware real y ejecuta instruccion a instruccion.",
       font=font(F_REG, 24), fill=(150, 165, 185))

chips = [
    ("ESP32-C3", "RISC-V RV32IMC", (60, 200, 170)),
    ("ESP32-WROOM-32", "Xtensa LX6, 38 pines", (120, 220, 120)),
    ("PIC16F84A", "PIC16, 14 bits", (110, 170, 255)),
    ("Arduino UNO R3", "AVR ATmega328P", (245, 170, 90)),
]

x0, y0 = 64, 268
cw, ch, gap = 268, 112, 20
for i, (name, arch, color) in enumerate(chips):
    x = x0 + (i % 2) * (cw + gap)
    y = y0 + (i // 2) * (ch + gap)
    rounded(d, (x, y, x + cw, y + ch), 14, (16, 22, 30), color + (0,), 2)
    d.rounded_rectangle((x, y, x + cw, y + ch), radius=14,
                        outline=color, width=2)
    d.rectangle((x, y + 18, x + 5, y + ch - 18), fill=color)
    d.text((x + 24, y + 22), name, font=font(F_BOLD, 26), fill=(240, 247, 255))
    d.text((x + 24, y + 60), arch, font=font(F_REG, 19), fill=(150, 168, 190))

# Pie
d.text((64, 552), "github.com/carlosenred/emumcu",
       font=font(F_MONO, 26), fill=(120, 210, 255))
d.text((64, 592), "MIT  ·  Windows x64  ·  sin instalar nada",
       font=font(F_REG, 20), fill=(130, 145, 165))

# Pines decorativos a la derecha
for i in range(14):
    y = 60 + i * 38
    color = (35, 48, 64) if i % 3 else (60, 90, 120)
    d.rounded_rectangle((1120, y, 1140, y + 18), radius=4, fill=color)
    d.rounded_rectangle((1150, y, 1170, y + 18), radius=4, fill=color)

img.save("docs/vista-previa.png", optimize=True)
print("OK: docs/vista-previa.png")
