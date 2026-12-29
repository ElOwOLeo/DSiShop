BLOCKSDS ?= /opt/blocksds/core

NAME := DSshop
GAME_TITLE := DSshop
GAME_SUBTITLE := Homebrew store
GAME_AUTHOR := DSshop
GAME_ICON := icon.bmp
SOURCEDIRS := source source/vendor
INCLUDEDIRS := include source

include $(BLOCKSDS)/sys/default_makefiles/rom_arm9/Makefile
