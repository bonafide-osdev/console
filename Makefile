C_CODE = main.c
ASM_CODE = 
CLEAN = console.bin

all: console.bin

USER_BIN_FILE = console
INSTALL_BINS = console.bin

include $(BUILD_HELPERS)/Makefile.common
include $(BUILD_HELPERS)/Makefile.user
