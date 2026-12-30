"""Icon and boot screens of the .wuhb, drawn with the app font. Run from the project folder."""
import math
from PIL import Image, ImageDraw, ImageFont

BG, PINK, LIME, WHITE = (24, 16, 40), (255, 62, 150), (190, 255, 50), (255, 255, 255)


def splat(d, x, y, r, c):
    d.ellipse((x - r, y - r, x + r, y + r), fill=c)
    for i in range(9):
        a, k = i * .698 + x, .82 + .3 * abs(math.sin(i * 2.7 + y))
        s = r / 4 + (i % 3) * r / 16
        px, py = x + math.cos(a) * r * k, y + math.sin(a) * r * k
        d.ellipse((px - s, py - s, px + s, py + s), fill=c)


def art(w, h, path):
    im = Image.new("RGB", (w, h), BG)
    d = ImageDraw.Draw(im)
    splat(d, w * .88, h * .14, h * .2, PINK)
    splat(d, w * .1, h * .88, h * .18, LIME)
    size = min(w // 7, h // 3)
    font = ImageFont.truetype("content/font.otf", size)
    for text, color, dy in (("SPLATFEST", PINK, -.55), ("INSTALLER", LIME, .55)):
        d.text((w / 2, h / 2 + size * dy), text, font=font, fill=color, anchor="mm",
               stroke_width=max(2, size // 14), stroke_fill=BG)
    im.save(path)


art(128, 128, "icon.png")
art(1280, 720, "tv.png")
art(854, 480, "drc.png")
