#!/usr/bin/env python3
"""Gera o icone preto/roxo do launcher Windows (shuriken roxo em fundo escuro).

Uso: python3 tools/make_icon.py [saida.ico]
Requer Pillow. O .ico gerado e embutido no exe via src/app.rc (windres).
"""
import math
import os
import sys

from PIL import Image, ImageDraw


def draw(size):
    s = size * 4  # supersampling
    img = Image.new("RGBA", (s, s), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    m = s * 0.03
    d.rounded_rectangle([m, m, s - m, s - m], radius=s * 0.20,
                        fill=(10, 6, 18, 255), outline=(124, 58, 237, 255),
                        width=max(2, int(s * 0.025)))
    # shuriken de 4 pontas
    cx = cy = s / 2
    outer, inner = s * 0.40, s * 0.13
    pts = []
    for i in range(8):
        ang = math.pi / 4 * i - math.pi / 2
        r = outer if i % 2 == 0 else inner
        pts.append((cx + r * math.cos(ang), cy + r * math.sin(ang)))
    d.polygon(pts, fill=(167, 139, 250, 255), outline=(237, 233, 255, 255))
    hole = s * 0.085
    d.ellipse([cx - hole, cy - hole, cx + hole, cy + hole],
              fill=(10, 6, 18, 255), outline=(124, 58, 237, 255),
              width=max(1, int(s * 0.012)))
    return img.resize((size, size), Image.LANCZOS)


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else os.path.join(
        os.path.dirname(os.path.abspath(__file__)), "..", "src", "app.ico")
    sizes = [16, 24, 32, 48, 64, 128, 256]
    base = draw(256)
    base.save(out, format="ICO", sizes=[(s, s) for s in sizes])
    print("OK:", out)


if __name__ == "__main__":
    main()
