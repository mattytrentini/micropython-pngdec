# Measures how long PNG decode and the display blit each take on-device,
# comparing the default little-endian decode (blit_buffer byte-swaps) against
# decoding directly to the display's big-endian wire format (blit_buffer
# skips the swap). Run with `mpremote run timing.py` -- doesn't touch
# main.py on the device.
import time
import pngdec
from st7789_pdp2 import ST7789

display = ST7789()

t0 = time.ticks_us()
p = pngdec.PNG()
p.open_file("demo_small.png")
t1 = time.ticks_us()
width, height = p.width, p.height

buf_le = bytearray(width * height * 2)
t2 = time.ticks_us()
p.decode(buf_le)  # default: little-endian, matches framebuf.RGB565
t3 = time.ticks_us()

buf_be = bytearray(width * height * 2)
t4 = time.ticks_us()
p.decode(buf_be, endianness=pngdec.RGB565_BIG_ENDIAN)
t5 = time.ticks_us()
p.close()

x = (display.width - width) // 2
y = (display.height - height) // 2

t6 = time.ticks_us()
display.blit_buffer(buf_le, x, y, width, height)  # swap_bytes=True (default)
t7 = time.ticks_us()

t8 = time.ticks_us()
display.blit_buffer(buf_be, x, y, width, height, swap_bytes=False)
t9 = time.ticks_us()

open_us = time.ticks_diff(t1, t0)
decode_le_us = time.ticks_diff(t3, t2)
decode_be_us = time.ticks_diff(t5, t4)
blit_swap_us = time.ticks_diff(t7, t6)
blit_noswap_us = time.ticks_diff(t9, t8)

print("image: %dx%d (%d bytes RGB565)" % (width, height, len(buf_le)))
print("open_file (read + header parse):        %7.2f ms" % (open_us / 1000))
print("decode (little-endian, default):        %7.2f ms" % (decode_le_us / 1000))
print("decode (big-endian, for direct display): %6.2f ms" % (decode_be_us / 1000))
print("blit_buffer, swap_bytes=True (default): %7.2f ms" % (blit_swap_us / 1000))
print("blit_buffer, swap_bytes=False:          %7.2f ms" % (blit_noswap_us / 1000))
print()
print("total, LE decode + swapping blit:   %7.2f ms" % ((open_us + decode_le_us + blit_swap_us) / 1000))
print("total, BE decode + non-swapping blit: %7.2f ms" % ((open_us + decode_be_us + blit_noswap_us) / 1000))
