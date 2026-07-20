# micropython-pngdec

MicroPython bindings for [bitbank2/PNGdec](https://github.com/bitbank2/PNGdec),
a small, dependency-free PNG decoder for embedded systems. Built as an
external C module (see [Architecture](#architecture) below) — decode a PNG
into an RGB565 buffer and hand it to `framebuf.FrameBuffer` or a display
driver.

```python
import pngdec
import framebuf

p = pngdec.PNG()
p.open_file("test.png")
width, height = p.width, p.height  # read these before decode()/close()

buf = bytearray(width * height * 2)  # RGB565
p.decode(buf)
p.close()

fb = framebuf.FrameBuffer(buf, width, height, framebuf.RGB565)
```

See `examples/decode_demo.py` for a runnable version, and
`tests/test_pngdec.py` for a pixel-accurate correctness check.

## Building

This repo vendors PNGdec as a git submodule and provides both a
`micropython.cmake` (for CMake-based ports: rp2, esp32, ...) and a
`micropython.mk` (for Make-based ports: unix, stm32, ...), so no changes to
your MicroPython checkout are needed.

```sh
git clone --recursive <this-repo-url> micropython-pngdec
```

**Unix port:**
```sh
cd micropython/ports/unix
make submodules
make USER_C_MODULES=/path/to/parent-of-micropython-pngdec -j$(nproc)
```
Note `USER_C_MODULES` must point at the *parent directory* of
`micropython-pngdec` (the Make-based build globs `$(USER_C_MODULES)/*/micropython.mk`),
not at `micropython-pngdec` itself.

**CMake ports (e.g. rp2):**
```sh
cd micropython/ports/rp2
make BOARD=RPI_PICO2 USER_C_MODULES=/path/to/micropython-pngdec/micropython.cmake
```
Here `USER_C_MODULES` points directly at the `micropython.cmake` file.

If you're building via [mpbuild](https://github.com/mattytrentini/mpbuild) instead
of `make` directly, note that its Docker container only bind-mounts the
MicroPython checkout itself — a `USER_C_MODULES` path outside that checkout
(e.g. a sibling directory like this repo) won't be visible inside the
container. Either copy/symlink this repo somewhere inside the checkout before
building (and clean it up afterwards), or build outside Docker with a plain
`make`/`cmake` invocation. Command form that worked:
```sh
mpbuild build RPI_PICO2 "" USER_C_MODULES=/path/reachable/from/inside/the/checkout/micropython.cmake
```
(the empty `""` is a required placeholder for the optional board *variant*
argument, otherwise mpbuild's CLI mis-parses `USER_C_MODULES=...` as a variant
name instead of an extra `make` argument.)

## API

- `pngdec.PNG()` — create a decoder instance.
- `.open_ram(data)` — parse a PNG already in memory (any object supporting
  the read buffer protocol: `bytes`, `bytearray`, `memoryview`, ...).
- `.open_file(path)` — read `path` fully into RAM (via the normal
  `open()`/`read()`/`close()` path) and parse it the same way.
- `.width`, `.height`, `.bpp` (bit depth per channel), `.has_alpha` — image
  info, available after a successful `open_*()` call.
- `.decode(buf, endianness=pngdec.RGB565_LITTLE_ENDIAN)` — decode the whole
  image as RGB565 into `buf` (anything supporting the write buffer
  protocol), which must be at least `width * height * 2` bytes. Little-endian
  (the default) matches `framebuf.RGB565`'s in-memory layout; pass
  `endianness=pngdec.RGB565_BIG_ENDIAN` instead if you're feeding a display
  driver that wants big-endian pixels on the wire (e.g. most SPI ST7789/
  ILI9341-style controllers) — this costs nothing extra in `decode()` itself
  (PNGdec's own RGB565 conversion takes the byte order as a parameter) and
  avoids a separate byte-swap pass over the whole buffer afterwards. See
  `examples/pico_display_pack_2/timing.py` for a measured ~8x end-to-end
  speedup from doing this instead of swapping post-hoc.
- `.close()` — free the decoder's internal buffers. Accessing `.width` etc.
  or calling `.decode()`/`.open_*()` after `close()` raises `ValueError`.

**Read image dimensions before calling `.close()`** — once closed, the
decoder object can no longer answer `.width`/`.height` (see
`examples/decode_demo.py`, which stores them in local variables right after
`open_file()`).

## Known limitations (v1)

- **RAM-only decode.** `open_file()` reads the whole compressed file into
  memory rather than streaming it through PNGdec's file-callback API. PNG
  files are almost always far smaller than their decoded RGB565 output, so
  this is rarely a real constraint, but very large source files on very
  constrained targets are a case where this matters.
- **No interlaced PNG support** (PNGdec itself doesn't support it — "too
  much RAM needed" on embedded targets). `.decode()` raises
  `NotImplementedError` for interlaced images.
- **No streaming/callback decode API.** `.decode()` always writes the whole
  image in one call; there's no per-scanline Python callback (yet) for
  drawing directly to a display without a full RGB565 buffer in RAM.
- **No automatic cleanup.** `PNG` objects allocate their ~40 KB working
  buffer via C++ `new`, not the MicroPython GC heap, and are not
  automatically freed when garbage collected — call `.close()` explicitly
  when done with an instance.
- Alpha/transparency is composited onto black when converting to RGB565
  (PNGdec's `getLineAsRGB565()` background-color behavior); there's no
  separate alpha-channel output.

## RAM usage

Each `PNG` instance needs roughly 40 KB for PNGdec's internal decode buffers
(its own vendored zlib inflate window, scanline buffers, etc. — see
`lib/PNGdec/src/PNGdec.h`'s `PNGIMAGE` struct), plus `width * height * 2`
bytes for the destination RGB565 buffer. Verified on the unix port and on
real RP2350 (Pico 2) hardware.

**rp2 port note:** `micropython.cmake` sets `MICROPY_C_HEAP_SIZE` to 64 KB if
it isn't already set to something non-zero. The rp2 port defaults this to
**0** (see `ports/rp2/CMakeLists.txt`: *"If a board uses malloc then it must
set this to at least 4096"*) since the port normally never calls
`malloc`/`new` at all. Our glue code does (`new PNG()`), and with a 0-byte
heap that allocation silently corrupts memory instead of failing cleanly —
this took down USB enumeration entirely (the board never got far enough to
enumerate, not even in a crash-visible way) until it was tracked down by
bisecting against a stub module with the same alloc pattern but no real
PNGdec code. If you're vendoring this into a larger project that also sets
`MICROPY_C_HEAP_SIZE` itself, make sure it stays large enough for at least
one live `PNG`/`JPEG` instance plus your other malloc users.

## Architecture

This is an **external C module** (compiled into a custom firmware build via
`USER_C_MODULES`), not a native `.mpy` module. A native module's restricted
API (no full libc/C++ support) would likely require modifying PNGdec itself,
which this project deliberately avoids — `lib/PNGdec` is an unmodified git
submodule.

- `lib/PNGdec/` — upstream PNGdec source (submodule, pinned to a tag).
- `src/pngdec_glue.cpp`/`.h` — thin `extern "C"` shim around PNGdec's C++
  `PNG` class (object lifecycle, and the `PNGDRAW` callback that writes each
  decoded scanline into the caller's buffer via `getLineAsRGB565()`).
- `src/modpngdec.c` — the actual MicroPython module: the `PNG` type, its
  methods/properties, and `MP_REGISTER_MODULE`.

## License

PNGdec itself is Apache License 2.0, © BitBank Software, Inc. (see
`lib/PNGdec/LICENSE`). This wrapper is MIT-licensed.
