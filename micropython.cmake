# CMake fragment for CMake-based ports (rp2, esp32, ...). Point USER_C_MODULES
# at this file, e.g.:
#   make USER_C_MODULES=/path/to/micropython-pngdec/micropython.cmake ...

add_library(usermod_pngdec INTERFACE)

set(PNGDEC_LIB_DIR "${CMAKE_CURRENT_LIST_DIR}/lib/PNGdec/src")

target_sources(usermod_pngdec INTERFACE
    ${CMAKE_CURRENT_LIST_DIR}/src/modpngdec.c
    ${CMAKE_CURRENT_LIST_DIR}/src/pngdec_glue.cpp
    ${PNGDEC_LIB_DIR}/PNGdec.cpp
    ${PNGDEC_LIB_DIR}/adler32.c
    ${PNGDEC_LIB_DIR}/crc32.c
    ${PNGDEC_LIB_DIR}/infback.c
    ${PNGDEC_LIB_DIR}/inffast.c
    ${PNGDEC_LIB_DIR}/inflate.c
    ${PNGDEC_LIB_DIR}/inftrees.c
    ${PNGDEC_LIB_DIR}/zutil.c
)

target_include_directories(usermod_pngdec INTERFACE
    ${CMAKE_CURRENT_LIST_DIR}/src
    ${PNGDEC_LIB_DIR}
)

# PNGdec's vendored zlib/Arduino headers key off __LINUX__/__MACH__ to pick a
# plain-libc build (see lib/PNGdec/src/PNGdec.h); without one of those defined
# it assumes an Arduino toolchain and pulls in <Arduino.h>, which doesn't
# exist here.
target_compile_definitions(usermod_pngdec INTERFACE
    __LINUX__
)

# PNGdec vendors zlib's inflate.c/infback.c, whose Duff's-device-style switch
# statements rely on intentional case fallthrough; it's upstream, unmodified
# code, not something we want to patch here.
target_compile_options(usermod_pngdec INTERFACE
    -Wno-implicit-fallthrough
)

target_link_libraries(usermod INTERFACE usermod_pngdec)
