BLOCKSDS ?= /opt/wonderful/thirdparty/blocksds/core

NAME := DSshop
GAME_TITLE := DSshop
GAME_SUBTITLE := Homebrew store
GAME_AUTHOR := DSshop
#GAME_ICON := icon.bmp
SOURCEDIRS := source
INCLUDEDIRS := include source

BLOCKSDSEXT ?= /opt/wonderful/thirdparty/blocksds/external
ARM7ELF := $(BLOCKSDS)/sys/arm7/main_core/arm7_dswifi.elf
LIBS := -ldswifi9 -lnds9 -lmbedcrypto -lmbedtls -lmbedx509
LIBDIRS := $(BLOCKSDS)/libs/dswifi $(BLOCKSDS)/libs/libnds $(BLOCKSDSEXT)/mbedtls

include $(BLOCKSDS)/sys/default_makefiles/rom_arm9/Makefile


