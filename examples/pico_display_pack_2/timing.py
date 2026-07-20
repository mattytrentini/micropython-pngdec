# Measures how long PNG decode and the display blit each take on-device.
# Run with `mpremote run timing.py` -- doesn't touch main.py on the device.
import time
import pngdec
from st7789_pdp2 import ST7789

display = ST7789()

t0 = time.ticks_us()
p = pngdec.PNG()
p.open_file("demo_small.png")
t1 = time.ticks_us()
width, height = p.width, p.height

buf = bytearray(width * height * 2)

t2 = time.ticks_us()
p.decode(buf)
t3 = time.ticks_us()
p.close()

x = (display.width - width) // 2
y = (display.height - height) // 2

t4 = time.ticks_us()
display.blit_buffer(buf, x, y, width, height)
t5 = time.ticks_us()

open_us = time.ticks_diff(t1, t0)
decode_us = time.ticks_diff(t3, t2)
blit_us = time.ticks_diff(t5, t4)

print("image: %dx%d (%d bytes RGB565)" % (width, height, len(buf)))
print("open_file (read + header parse): %.2f ms" % (open_us / 1000))
print("decode:                          %.2f ms" % (decode_us / 1000))
print("blit_buffer (byteswap + SPI out): %.2f ms" % (blit_us / 1000))
print("total (open+decode+blit):        %.2f ms" % ((open_us + decode_us + blit_us) / 1000))
