// Thin C-callable shim over bitbank2/PNGdec's C++ API.
//
// Keeps every PNGdec.h/PNGdec.cpp detail (the PNG class, PNGDRAW callback,
// etc.) out of the MicroPython module file, which must stay plain C so the
// usual MP_DEFINE_CONST_FUN_OBJ_*/MP_REGISTER_MODULE macros apply cleanly.
#ifndef MICROPY_PNGDEC_GLUE_H
#define MICROPY_PNGDEC_GLUE_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Allocates a new PNGdec decoder instance (opaque handle), or NULL on
// allocation failure.
void *pngdec_new(void);

// Frees a decoder instance created by pngdec_new().
void pngdec_delete(void *inst);

// Parses the PNG header from an in-memory buffer. `data` must remain valid
// until decode() has been called (or the instance is deleted) since PNGdec
// re-reads from it during decode(). Returns 0 on success, non-zero on
// failure (call pngdec_get_last_error() for the PNG_* error code).
int pngdec_open_ram(void *inst, uint8_t *data, int data_size);

// Resets internal decode state (mirrors PNG::close()); does not free the
// instance itself.
void pngdec_close(void *inst);

int pngdec_get_width(void *inst);
int pngdec_get_height(void *inst);
int pngdec_get_bpp(void *inst);
int pngdec_has_alpha(void *inst);
int pngdec_is_interlaced(void *inst);
int pngdec_get_last_error(void *inst);

// Mirrors PNGdec.h's PNG_RGB565_LITTLE_ENDIAN/PNG_RGB565_BIG_ENDIAN values
// (0/1) so modpngdec.c doesn't need to include PNGdec.h directly.
enum {
    PNGDEC_RGB565_LITTLE_ENDIAN = 0,
    PNGDEC_RGB565_BIG_ENDIAN = 1,
};

// Decodes the whole image as RGB565 into `dest` (at least width*height*2
// bytes, checked by the caller before calling this), in the given byte
// order. Many display controllers (e.g. ST7789 over SPI) want big-endian
// RGB565 on the wire, so requesting that directly here avoids a separate
// byte-swap pass over the whole buffer. Little-endian matches
// framebuf.RGB565's in-memory layout instead. Returns PNG_SUCCESS (0) on
// success, or a PNG_* error code.
int pngdec_decode_rgb565(void *inst, uint8_t *dest, size_t dest_len, int endianness);

#ifdef __cplusplus
}
#endif

#endif // MICROPY_PNGDEC_GLUE_H
