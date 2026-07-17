# CMake fragment for CMake-based ports (rp2, esp32, ...). Point USER_C_MODULES
# at this file, e.g.:
#   make USER_C_MODULES=/path/to/micropython-pngdec/micropython.cmake ...

# The rp2 port defaults MICROPY_C_HEAP_SIZE (the linker-reserved region for
# malloc/new, separate from MicroPython's own GC heap) to 0 -- see
# ports/rp2/CMakeLists.txt: "If a board uses malloc then it must set this to
# at least 4096." Our glue code allocates PNGdec's ~40 KB working buffer via
# C++ `new`, which goes through malloc; with a 0-byte heap that allocation
# corrupts memory instead of failing cleanly, hanging the board before USB
# even comes up. This `set()` runs in the including CMakeLists.txt's scope
# (py/usermod.cmake includes user micropython.cmake files directly, not via
# a function), so it reaches the target_link_options() call that consumes it
# later in the same file.
if(NOT MICROPY_C_HEAP_SIZE OR "${MICROPY_C_HEAP_SIZE}" STREQUAL "0")
    set(MICROPY_C_HEAP_SIZE 65536)
endif()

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
#
# -fno-exceptions/-fno-rtti/-fno-unwind-tables: PNGdec never throws (our glue
# only uses `new (std::nothrow)`, which never needs exception support), and
# this is the first C++ translation unit linked into the rp2 port's firmware.
# Pulling in C++ exception-unwind metadata (.ARM.extab/.ARM.exidx) that a
# bare-metal linker script never designed for can corrupt the image in ways
# that link successfully but fail at boot, so keep C++ support minimal.
target_compile_options(usermod_pngdec INTERFACE
    -Wno-implicit-fallthrough
    $<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions -fno-rtti -fno-unwind-tables -fno-asynchronous-unwind-tables>
)

target_link_libraries(usermod INTERFACE usermod_pngdec)
