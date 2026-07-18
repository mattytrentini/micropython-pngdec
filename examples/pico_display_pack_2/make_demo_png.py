from PIL import Image, ImageDraw, ImageFont
import math

W, H = 320, 240
img = Image.new("RGB", (W, H))
px = img.load()

# Diagonal HSV-ish gradient background so we can visually confirm smooth
# truecolor decoding (not just flat blocks like the earlier unit-test PNG).
for y in range(H):
    for x in range(W):
        hue = ((x / W) + (y / H)) / 2.0
        i = int(hue * 6)
        f = hue * 6 - i
        v = 255
        p, q, t = 0, int(v * (1 - f)), int(v * f)
        if i % 6 == 0:
            r, g, b = v, t, p
        elif i % 6 == 1:
            r, g, b = q, v, p
        elif i % 6 == 2:
            r, g, b = p, v, t
        elif i % 6 == 3:
            r, g, b = p, q, v
        elif i % 6 == 4:
            r, g, b = t, p, v
        else:
            r, g, b = v, p, q
        px[x, y] = (r, g, b)

draw = ImageDraw.Draw(img)

# A ring of circles plus a filled center circle, purely to have some crisp
# geometric edges alongside the gradient.
cx, cy = W // 2, H // 2
for i in range(8):
    ang = i * (2 * math.pi / 8)
    r = 70
    x = cx + int(r * math.cos(ang))
    y = cy + int(r * math.sin(ang))
    draw.ellipse((x - 10, y - 10, x + 10, y + 10), fill=(255, 255, 255), outline=(0, 0, 0))
draw.ellipse((cx - 28, cy - 28, cx + 28, cy + 28), fill=(20, 20, 20), outline=(255, 255, 255), width=2)

try:
    font = ImageFont.load_default()
except Exception:
    font = None
text = "MicroPython + PNGdec"
if font is not None:
    bbox = draw.textbbox((0, 0), text, font=font)
    tw, th = bbox[2] - bbox[0], bbox[3] - bbox[1]
    draw.rectangle((0, H - th - 10, tw + 8, H), fill=(0, 0, 0))
    draw.text((4, H - th - 8), text, fill=(255, 255, 255), font=font)

# demo_small.png (160x120, ~38KB decoded as RGB565) is what demo.py actually
# uses: a plain RP2040 Pico only has 256KB total RAM, and a full 320x240
# RGB565 buffer (150KB) plus PNGdec's ~40KB decoder object doesn't leave
# enough headroom for MicroPython's own runtime. Boards with more RAM (Pico
# 2 / RP2350, ESP32, ...) can use the full-size image directly.
img.save("demo.png")
img.resize((160, 120), Image.LANCZOS).save("demo_small.png")
print("saved", img.size, "and a 160x120 downscale")
