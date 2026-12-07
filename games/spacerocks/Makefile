# SPDX-License-Identifier: GPL-3.0-only
ID := spacerocks
NAME := Spacerocks
VERSION := 1.0
AUTHOR := RepriseOS contributors
LICENSE := GPL-3.0-only
REPOSITORY := https://github.com/RepriseOS/homebrew
SOURCES := main.c game.c
ICON := icon.png
FILES := fire.wav thrust.wav explode.wav ship.wav ufo.wav \
    COPYING.GPL COPYING.EAPP-SDK
HEAP_KIB := 256
LAB ?= $(abspath $(realpath .)/../../../osos-lab)
SDK ?= $(LAB)/eapp-sdk
CROSS_COMPILE ?= $(LAB)/toolchains/rockbox-arm/bin/arm-elf-eabi-

# The icon and the sound effects are computed at build time.
icon.png: icon.py
	python3 $< $@

%.wav: sounds.py
	python3 $< $@

include $(SDK)/eapp.mk

COPYING.GPL: $(LAB)/COPYING
	cp $< $@
COPYING.EAPP-SDK: $(SDK)/LICENSE-MIT
	cp $< $@

include ../release.mk
