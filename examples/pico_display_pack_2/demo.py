# Decode demo_small.png with pngdec and show it on a Pimoroni Pico Display
# Pack 2.0 (ST7789, 320x240) attached to a Raspberry Pi Pico.
#
# The image is 160x120 (not the full 320x240 panel resolution) because a
# plain RP2040 Pico only has 256KB of RAM total -- a full-screen RGB565
# buffer (150KB) plus the ~40KB PNGdec decoder object doesn't leave enough
# headroom for MicroPython's own runtime. This is exactly the RAM ceiling
# the README's "no streaming/callback API yet" limitation is about: a
# per-scanline callback would let much larger images decode straight to a
# display without a full-image buffer.
import pngdec
from st7789_pdp2 import ST7789

display = ST7789()
display.fill(b"\x00\x00")  # black background so the centered image stands out

p = pngdec.PNG()
p.open_file("demo_small.png")
width, height = p.width, p.height
print("decoding %dx%d PNG..." % (width, height))

buf = bytearray(width * height * 2)
# Decode straight to the ST7789's big-endian wire format so blit_buffer can
# skip its (slow, pure-Python) byte-swap loop entirely -- see timing.py.
p.decode(buf, endianness=pngdec.RGB565_BIG_ENDIAN)
p.close()

x = (display.width - width) // 2
y = (display.height - height) // 2
print("blitting to display at (%d, %d)..." % (x, y))
display.blit_buffer(buf, x, y, width, height, swap_bytes=False)
print("done")
