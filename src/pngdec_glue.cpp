// C++ implementation of pngdec_glue.h, wrapping bitbank2/PNGdec's PNG class.
extern "C" {
#include "pngdec_glue.h"
}

#include "PNGdec.h"

#include <new>

namespace {

// Passed to PNG::decode() as pUser and handed back to PNGDrawCallback via
// PNGDRAW::pUser on every decoded scanline.
struct DecodeCtx {
    PNG *png;
    uint8_t *dest;
    int width;
    int height;
    int endianness; // PNG_RGB565_LITTLE_ENDIAN or PNG_RGB565_BIG_ENDIAN
};

int PNGDrawCallback(PNGDRAW *pDraw) {
    DecodeCtx *ctx = static_cast<DecodeCtx *>(pDraw->pUser);
    if (pDraw->y < 0 || pDraw->y >= ctx->height) {
        // Shouldn't happen for a non-interlaced image, but don't write out
        // of bounds if it ever does.
        return 1;
    }
    uint16_t *dst_row = reinterpret_cast<uint16_t *>(ctx->dest + (size_t)pDraw->y * ctx->width * 2);
    // u32Bkgd = 0 composites any transparent/alpha pixels onto black.
    ctx->png->getLineAsRGB565(pDraw, dst_row, ctx->endianness, 0);
    return 1; // 1 = continue decoding
}

} // namespace

extern "C" void *pngdec_new(void) {
    return new (std::nothrow) PNG();
}

extern "C" void pngdec_delete(void *inst) {
    delete static_cast<PNG *>(inst);
}

extern "C" int pngdec_open_ram(void *inst, uint8_t *data, int data_size) {
    return static_cast<PNG *>(inst)->openRAM(data, data_size, PNGDrawCallback);
}

extern "C" void pngdec_close(void *inst) {
    static_cast<PNG *>(inst)->close();
}

extern "C" int pngdec_get_width(void *inst) {
    return static_cast<PNG *>(inst)->getWidth();
}

extern "C" int pngdec_get_height(void *inst) {
    return static_cast<PNG *>(inst)->getHeight();
}

extern "C" int pngdec_get_bpp(void *inst) {
    return static_cast<PNG *>(inst)->getBpp();
}

extern "C" int pngdec_has_alpha(void *inst) {
    return static_cast<PNG *>(inst)->hasAlpha();
}

extern "C" int pngdec_is_interlaced(void *inst) {
    return static_cast<PNG *>(inst)->isInterlaced();
}

extern "C" int pngdec_get_last_error(void *inst) {
    return static_cast<PNG *>(inst)->getLastError();
}

extern "C" int pngdec_decode_rgb565(void *inst, uint8_t *dest, size_t dest_len, int endianness) {
    PNG *png = static_cast<PNG *>(inst);
    int width = png->getWidth();
    int height = png->getHeight();
    if (width <= 0 || height <= 0) {
        return PNG_INVALID_PARAMETER;
    }
    if (dest_len < (size_t)width * (size_t)height * 2) {
        return PNG_NO_BUFFER;
    }
    DecodeCtx ctx = { png, dest, width, height, endianness };
    return png->decode(&ctx, 0);
}
