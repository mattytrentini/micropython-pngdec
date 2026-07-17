# Functional test for the pngdec module. Run on the unix port from this
# repo's tests/ directory, e.g.:
#   ports/unix/build-standard/micropython tests/test_pngdec.py
#
# Decodes examples/test.png (a hand-built 4x4 truecolor PNG, one solid color
# per 2x2 quadrant: red/green/blue/yellow) and checks specific RGB565 pixel
# values to catch row/column/stride mixups.
import pngdec

RED = 0xF800
GREEN = 0x07E0
BLUE = 0x001F
YELLOW = 0xFFE0


def get_pixel(buf, width, x, y):
    off = (y * width + x) * 2
    return buf[off] | (buf[off + 1] << 8)


def main():
    p = pngdec.PNG()
    p.open_file("examples/test.png")
    assert p.width == 4, p.width
    assert p.height == 4, p.height
    assert p.bpp == 8, p.bpp  # bit depth per channel, not total bits/pixel
    assert not p.has_alpha

    buf = bytearray(p.width * p.height * 2)
    p.decode(buf)

    expected = {
        (0, 0): RED, (1, 0): RED, (0, 1): RED, (1, 1): RED,
        (2, 0): GREEN, (3, 0): GREEN, (2, 1): GREEN, (3, 1): GREEN,
        (0, 2): BLUE, (1, 2): BLUE, (0, 3): BLUE, (1, 3): BLUE,
        (2, 2): YELLOW, (3, 2): YELLOW, (2, 3): YELLOW, (3, 3): YELLOW,
    }
    for (x, y), want in expected.items():
        got = get_pixel(buf, p.width, x, y)
        assert got == want, "pixel (%d,%d): got 0x%04x, want 0x%04x" % (x, y, got, want)

    p.close()
    print("PASS")


main()
