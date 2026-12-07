# SPDX-License-Identifier: GPL-3.0-only
ID := 2048
NAME := 2048
VERSION := 1.0
AUTHOR := RepriseOS contributors
LICENSE := GPL-3.0-only
REPOSITORY := https://github.com/RepriseOS/homebrew
SOURCES := main.c game.c
ICON := icon.png
IMAGES := tiles.png
FILES := COPYING.GPL COPYING.EAPP-SDK
HEAP_KIB := 256
LAB ?= $(abspath $(realpath .)/../../../osos-lab)
SDK ?= $(LAB)/eapp-sdk
CROSS_COMPILE ?= $(LAB)/toolchains/rockbox-arm/bin/arm-elf-eabi-

# The icon is the 2048 tile of the strip, scaled to 55 x 55.
icon.png: icon.py tiles.png
	python3 icon.py tiles.png $@

include $(SDK)/eapp.mk

COPYING.GPL: $(LAB)/COPYING
	cp $< $@
COPYING.EAPP-SDK: $(SDK)/LICENSE-MIT
	cp $< $@

include ../release.mk
