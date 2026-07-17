# Decode a PNG into an RGB565 framebuf.FrameBuffer, ready to blit to a
# display driver's own buffer or draw over with framebuf's primitives.
#
# Run from this repo's root, e.g.:
#   ports/unix/build-standard/micropython examples/decode_demo.py
import framebuf
import pngdec

p = pngdec.PNG()
p.open_file("examples/test.png")
print("image size: %dx%d, %d-bit, alpha=%s" % (p.width, p.height, p.bpp, p.has_alpha))

width, height = p.width, p.height
buf = bytearray(width * height * 2)
p.decode(buf)
p.close()

fb = framebuf.FrameBuffer(buf, width, height, framebuf.RGB565)

# Print each pixel as a hex RGB565 value, just to show the buffer is usable
# without a real display attached.
for y in range(height):
    row = []
    for x in range(width):
        row.append("%04x" % fb.pixel(x, y))
    print(" ".join(row))
