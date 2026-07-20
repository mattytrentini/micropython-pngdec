// MicroPython bindings for bitbank2/PNGdec (https://github.com/bitbank2/PNGdec),
// via the C++ shim in pngdec_glue.cpp/.h.
//
// Usage:
//   import pngdec
//   p = pngdec.PNG()
//   p.open_file("test.png")          # or p.open_ram(data)
//   buf = bytearray(p.width * p.height * 2)   # RGB565
//   p.decode(buf)                    # or decode(buf, endianness=pngdec.RGB565_BIG_ENDIAN)
//   p.close()
#include "py/builtin.h"
#include "py/runtime.h"

#include "pngdec_glue.h"

typedef struct _pngdec_obj_t {
    mp_obj_base_t base;
    void *png; // opaque PNGdec instance; NULL once closed
    mp_obj_t data_ref; // keeps the source buffer alive between open_*() and decode()
} pngdec_obj_t;

static void pngdec_check_open(pngdec_obj_t *self) {
    if (self->png == NULL) {
        mp_raise_ValueError(MP_ERROR_TEXT("PNG already closed"));
    }
}

static void pngdec_raise_on_error(pngdec_obj_t *self, int err) {
    if (err != 0) {
        mp_raise_msg_varg(&mp_type_OSError, MP_ERROR_TEXT("PNGdec error %d"), pngdec_get_last_error(self->png));
    }
}

static mp_obj_t pngdec_do_open_ram(pngdec_obj_t *self, mp_obj_t data_in) {
    mp_buffer_info_t bufinfo;
    mp_get_buffer_raise(data_in, &bufinfo, MP_BUFFER_READ);
    int err = pngdec_open_ram(self->png, (uint8_t *)bufinfo.buf, (int)bufinfo.len);
    pngdec_raise_on_error(self, err);
    // Retain a reference so the GC can't reclaim the compressed data before
    // decode() re-reads from it.
    self->data_ref = data_in;
    return mp_const_none;
}

static mp_obj_t pngdec_png_open_ram(mp_obj_t self_in, mp_obj_t data_in) {
    pngdec_obj_t *self = MP_OBJ_TO_PTR(self_in);
    pngdec_check_open(self);
    return pngdec_do_open_ram(self, data_in);
}
static MP_DEFINE_CONST_FUN_OBJ_2(pngdec_png_open_ram_obj, pngdec_png_open_ram);

static mp_obj_t pngdec_png_open_file(mp_obj_t self_in, mp_obj_t path_in) {
    pngdec_obj_t *self = MP_OBJ_TO_PTR(self_in);
    pngdec_check_open(self);

    // Read the whole (compressed) file into RAM via the normal Python
    // open()/read()/close() path, then decode from that buffer. PNG/JPEG
    // source files are almost always much smaller than their decoded
    // output, so this avoids needing to bind PNGdec's file-callback API.
    mp_obj_t open_args[2] = { path_in, MP_OBJ_NEW_QSTR(MP_QSTR_rb) };
    mp_obj_t file = mp_call_function_n_kw(MP_OBJ_FROM_PTR(&mp_builtin_open_obj), 2, 0, open_args);

    mp_obj_t dest[2];
    mp_load_method(file, MP_QSTR_read, dest);
    mp_obj_t data = mp_call_method_n_kw(0, 0, dest);

    mp_load_method(file, MP_QSTR_close, dest);
    mp_call_method_n_kw(0, 0, dest);

    return pngdec_do_open_ram(self, data);
}
static MP_DEFINE_CONST_FUN_OBJ_2(pngdec_png_open_file_obj, pngdec_png_open_file);

static mp_obj_t pngdec_png_decode(size_t n_args, const mp_obj_t *pos_args, mp_map_t *kw_args) {
    enum { ARG_buf, ARG_endianness };
    static const mp_arg_t allowed_args[] = {
        { MP_QSTR_buf, MP_ARG_REQUIRED | MP_ARG_OBJ, {.u_obj = MP_ROM_NONE} },
        { MP_QSTR_endianness, MP_ARG_KW_ONLY | MP_ARG_INT, {.u_int = PNGDEC_RGB565_LITTLE_ENDIAN} },
    };
    pngdec_obj_t *self = MP_OBJ_TO_PTR(pos_args[0]);
    mp_arg_val_t args[MP_ARRAY_SIZE(allowed_args)];
    mp_arg_parse_all(n_args - 1, pos_args + 1, kw_args, MP_ARRAY_SIZE(allowed_args), allowed_args, args);

    pngdec_check_open(self);

    int width = pngdec_get_width(self->png);
    int height = pngdec_get_height(self->png);
    if (width <= 0 || height <= 0) {
        mp_raise_ValueError(MP_ERROR_TEXT("no image opened"));
    }
    if (pngdec_is_interlaced(self->png)) {
        mp_raise_NotImplementedError(MP_ERROR_TEXT("interlaced PNG not supported"));
    }

    mp_buffer_info_t bufinfo;
    mp_get_buffer_raise(args[ARG_buf].u_obj, &bufinfo, MP_BUFFER_WRITE);
    size_t need = (size_t)width * (size_t)height * 2;
    if (bufinfo.len < need) {
        mp_raise_ValueError(MP_ERROR_TEXT("destination buffer too small"));
    }

    int endianness = args[ARG_endianness].u_int;
    if (endianness != PNGDEC_RGB565_LITTLE_ENDIAN && endianness != PNGDEC_RGB565_BIG_ENDIAN) {
        mp_raise_ValueError(MP_ERROR_TEXT("invalid endianness"));
    }

    int err = pngdec_decode_rgb565(self->png, (uint8_t *)bufinfo.buf, bufinfo.len, endianness);
    pngdec_raise_on_error(self, err);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_KW(pngdec_png_decode_obj, 1, pngdec_png_decode);

static mp_obj_t pngdec_png_close(mp_obj_t self_in) {
    pngdec_obj_t *self = MP_OBJ_TO_PTR(self_in);
    if (self->png != NULL) {
        pngdec_delete(self->png);
        self->png = NULL;
    }
    self->data_ref = mp_const_none;
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_1(pngdec_png_close_obj, pngdec_png_close);

static mp_obj_t pngdec_png_make_new(const mp_obj_type_t *type, size_t n_args, size_t n_kw, const mp_obj_t *args) {
    mp_arg_check_num(n_args, n_kw, 0, 0, false);
    pngdec_obj_t *self = mp_obj_malloc(pngdec_obj_t, type);
    self->png = pngdec_new();
    self->data_ref = mp_const_none;
    if (self->png == NULL) {
        mp_raise_msg(&mp_type_MemoryError, MP_ERROR_TEXT("failed to allocate PNG decoder"));
    }
    return MP_OBJ_FROM_PTR(self);
}

// Read-only properties: PNG.width, .height, .bpp, .has_alpha.
static void pngdec_png_attr(mp_obj_t self_in, qstr attr, mp_obj_t *dest) {
    if (dest[0] != MP_OBJ_NULL) {
        // Not a store/delete target we support; continue normal lookup
        // (methods in the locals dict, or AttributeError).
        dest[1] = MP_OBJ_SENTINEL;
        return;
    }
    pngdec_obj_t *self = MP_OBJ_TO_PTR(self_in);
    switch (attr) {
        case MP_QSTR_width:
            pngdec_check_open(self);
            dest[0] = mp_obj_new_int(pngdec_get_width(self->png));
            return;
        case MP_QSTR_height:
            pngdec_check_open(self);
            dest[0] = mp_obj_new_int(pngdec_get_height(self->png));
            return;
        case MP_QSTR_bpp:
            pngdec_check_open(self);
            dest[0] = mp_obj_new_int(pngdec_get_bpp(self->png));
            return;
        case MP_QSTR_has_alpha:
            pngdec_check_open(self);
            dest[0] = mp_obj_new_bool(pngdec_has_alpha(self->png) != 0);
            return;
        default:
            dest[1] = MP_OBJ_SENTINEL;
            return;
    }
}

static const mp_rom_map_elem_t pngdec_png_locals_dict_table[] = {
    { MP_ROM_QSTR(MP_QSTR_open_ram), MP_ROM_PTR(&pngdec_png_open_ram_obj) },
    { MP_ROM_QSTR(MP_QSTR_open_file), MP_ROM_PTR(&pngdec_png_open_file_obj) },
    { MP_ROM_QSTR(MP_QSTR_decode), MP_ROM_PTR(&pngdec_png_decode_obj) },
    { MP_ROM_QSTR(MP_QSTR_close), MP_ROM_PTR(&pngdec_png_close_obj) },
};
static MP_DEFINE_CONST_DICT(pngdec_png_locals_dict, pngdec_png_locals_dict_table);

MP_DEFINE_CONST_OBJ_TYPE(
    pngdec_type_PNG,
    MP_QSTR_PNG,
    MP_TYPE_FLAG_NONE,
    make_new, pngdec_png_make_new,
    attr, pngdec_png_attr,
    locals_dict, &pngdec_png_locals_dict
    );

static const mp_rom_map_elem_t pngdec_module_globals_table[] = {
    { MP_ROM_QSTR(MP_QSTR___name__), MP_ROM_QSTR(MP_QSTR_pngdec) },
    { MP_ROM_QSTR(MP_QSTR_PNG), MP_ROM_PTR(&pngdec_type_PNG) },
    { MP_ROM_QSTR(MP_QSTR_RGB565_LITTLE_ENDIAN), MP_ROM_INT(PNGDEC_RGB565_LITTLE_ENDIAN) },
    { MP_ROM_QSTR(MP_QSTR_RGB565_BIG_ENDIAN), MP_ROM_INT(PNGDEC_RGB565_BIG_ENDIAN) },
};
static MP_DEFINE_CONST_DICT(pngdec_module_globals, pngdec_module_globals_table);

const mp_obj_module_t pngdec_user_cmodule = {
    .base = { &mp_type_module },
    .globals = (mp_obj_dict_t *)&pngdec_module_globals,
};

MP_REGISTER_MODULE(MP_QSTR_pngdec, pngdec_user_cmodule);
