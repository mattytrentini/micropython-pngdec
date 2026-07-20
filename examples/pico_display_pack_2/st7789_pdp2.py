# Minimal MicroPython driver for the Pimoroni Pico Display Pack 2.0
# (ST7789, 320x240), wired to a Raspberry Pi Pico's front SPI header:
#   SCK=18  MOSI=19  CS=17  DC=16  BL=20 (backlight, active high)
# MISO is not connected (write-only display) and RESET is tied to the
# Pico's own RUN pin (not a separate GPIO) -- so this driver only ever
# does a *software* reset (SWRESET), never toggles a reset pin.
#
# Init sequence, pin mapping, MADCTL/CASET/RASET values and the "always
# send INVON" quirk are all taken from Pimoroni's own pimoroni-pico C++
# driver (drivers/st7789/st7789.cpp), since Pimoroni doesn't publish a
# separate datasheet for this board.
from machine import Pin, SPI
import time

_SWRESET = 0x01
_SLPOUT = 0x11
_INVON = 0x21
_DISPON = 0x29
_CASET = 0x2A
_RASET = 0x2B
_RAMWR = 0x2C
_MADCTL = 0x36
_COLMOD = 0x3A

_MADCTL_VALUE = 0x70  # COL_ORDER | SWAP_XY | SCAN_ORDER, RGB (not BGR)

WIDTH = 320
HEIGHT = 240


class ST7789:
    def __init__(self, spi=None, cs=17, dc=16, bl=20, baudrate=62_500_000):
        # miso=None is required: leaving it unspecified makes machine.SPI
        # default MISO to GP16 on this SPI0 instance, which collides with
        # our DC pin (also GP16) and corrupts DC's line state mid-transfer.
        self.spi = spi or SPI(0, baudrate=baudrate, sck=Pin(18), mosi=Pin(19), miso=None)
        self.cs = Pin(cs, Pin.OUT, value=1)
        self.dc = Pin(dc, Pin.OUT, value=0)
        self.bl = Pin(bl, Pin.OUT, value=0)
        self.width = WIDTH
        self.height = HEIGHT
        self._init_display()
        self.bl.value(1)

    def _write(self, dc_value, data):
        self.dc.value(dc_value)
        self.cs.value(0)
        self.spi.write(data)
        self.cs.value(1)

    def _cmd(self, cmd, data=None):
        self._write(0, bytes([cmd]))
        if data is not None:
            self._write(1, data)

    def _init_display(self):
        self._cmd(_SWRESET)
        time.sleep_ms(150)
        self._cmd(_COLMOD, b"\x05")  # 16bpp/RGB565
        self._cmd(0xB2, b"\x0c\x0c\x00\x33\x33")  # PORCTRL
        self._cmd(0xC0, b"\x2c")  # LCMCTRL
        self._cmd(0xC2, b"\x01")  # VDVVRHEN
        self._cmd(0xC3, b"\x12")  # VRHS
        self._cmd(0xC4, b"\x20")  # VDVS
        self._cmd(0xD0, b"\xa4\xa1")  # PWCTRL1
        self._cmd(0xC6, b"\x0f")  # FRCTRL2
        self._cmd(0xB0, b"\x00\xc0")  # RAMCTRL
        self._cmd(0xB7, b"\x35")  # GCTRL
        self._cmd(0xBB, b"\x1f")  # VCOMS
        self._cmd(0xE0, b"\xd0\x08\x11\x08\x0c\x15\x39\x33\x50\x36\x13\x14\x29\x2d")  # GMCTRP1
        self._cmd(0xE1, b"\xd0\x08\x10\x08\x06\x06\x39\x44\x51\x0b\x16\x14\x2f\x31")  # GMCTRN1
        self._cmd(_INVON)  # panel is normally-inverted; required
        self._cmd(_SLPOUT)
        self._cmd(_DISPON)
        time.sleep_ms(100)
        self._cmd(_MADCTL, bytes([_MADCTL_VALUE]))

    def _set_window(self, x, y, w, h):
        self._cmd(_CASET, x.to_bytes(2, "big") + (x + w - 1).to_bytes(2, "big"))
        self._cmd(_RASET, y.to_bytes(2, "big") + (y + h - 1).to_bytes(2, "big"))

    def fill(self, color565_be):
        self._set_window(0, 0, self.width, self.height)
        self._cmd(_RAMWR)
        line = color565_be * self.width
        for _ in range(self.height):
            self._write(1, line)

    def blit_buffer(self, buf, x, y, w, h, swap_bytes=True):
        # `buf` is assumed little-endian RGB565 (matching framebuf.RGB565,
        # and pngdec's *default* output) by default, but the ST7789 wire
        # format is big-endian per pixel -- swap_bytes=True (the default)
        # swaps each pair of bytes before sending. (MicroPython's bytearray
        # slicing only supports step=1, so this is a plain loop -- and it's
        # slow: ~390ms for a 160x120 buffer, dwarfing everything else in
        # this driver. Pass swap_bytes=False and decode directly with
        # pngdec.PNG.decode(buf, endianness=pngdec.RGB565_BIG_ENDIAN) to
        # skip this loop entirely -- see timing.py.)
        if swap_bytes:
            swapped = bytearray(len(buf))
            for i in range(0, len(buf), 2):
                swapped[i] = buf[i + 1]
                swapped[i + 1] = buf[i]
            buf = swapped
        self._set_window(x, y, w, h)
        self._cmd(_RAMWR)
        self._write(1, buf)
