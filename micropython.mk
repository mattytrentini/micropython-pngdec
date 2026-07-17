# Makefile fragment for Make-based ports (unix, stm32, ...). Point
# USER_C_MODULES at the directory containing this file, e.g.:
#   make USER_C_MODULES=/path/to/micropython-pngdec ...

PNGDEC_MOD_DIR := $(USERMOD_DIR)
PNGDEC_LIB_DIR := $(PNGDEC_MOD_DIR)/lib/PNGdec/src

SRC_USERMOD += $(PNGDEC_MOD_DIR)/src/modpngdec.c
SRC_USERMOD_CXX += $(PNGDEC_MOD_DIR)/src/pngdec_glue.cpp

SRC_USERMOD_LIB_CXX += $(PNGDEC_LIB_DIR)/PNGdec.cpp

SRC_USERMOD_LIB_C += \
	$(PNGDEC_LIB_DIR)/adler32.c \
	$(PNGDEC_LIB_DIR)/crc32.c \
	$(PNGDEC_LIB_DIR)/infback.c \
	$(PNGDEC_LIB_DIR)/inffast.c \
	$(PNGDEC_LIB_DIR)/inflate.c \
	$(PNGDEC_LIB_DIR)/inftrees.c \
	$(PNGDEC_LIB_DIR)/zutil.c

# See micropython.cmake for why __LINUX__ is defined unconditionally: it
# selects PNGdec's plain-libc header path instead of <Arduino.h>.
# -Wno-implicit-fallthrough: PNGdec vendors zlib's inflate.c/infback.c, whose
# Duff's-device-style switch statements rely on intentional case fallthrough;
# it's upstream, unmodified code, not something we want to patch here.
# -fno-exceptions/-fno-rtti/-fno-unwind-tables: see micropython.cmake for why
# (avoids C++ exception-unwind metadata on bare-metal targets never designed
# to accommodate it; PNGdec never throws).
CFLAGS_USERMOD += -I$(PNGDEC_MOD_DIR)/src -I$(PNGDEC_LIB_DIR) -D__LINUX__ -Wno-implicit-fallthrough
CXXFLAGS_USERMOD += -I$(PNGDEC_MOD_DIR)/src -I$(PNGDEC_LIB_DIR) -D__LINUX__ -std=c++11 -Wno-implicit-fallthrough \
	-fno-exceptions -fno-rtti -fno-unwind-tables -fno-asynchronous-unwind-tables

LIBS_USERMOD += -lstdc++
