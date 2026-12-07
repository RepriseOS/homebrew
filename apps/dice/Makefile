# SPDX-License-Identifier: GPL-3.0-only
ID := dice
NAME := Dice
VERSION := 1.0
AUTHOR := RepriseOS contributors
LICENSE := GPL-3.0-only
REPOSITORY := https://github.com/RepriseOS/homebrew
KIND := app
SOURCES := main.c dice.c solids.c
ICON := icon.png
FILES := COPYING.GPL COPYING.EAPP-SDK
HEAP_KIB := 320
LAB ?= $(abspath $(realpath .)/../../../osos-lab)
SDK ?= $(LAB)/eapp-sdk
CROSS_COMPILE ?= $(LAB)/toolchains/rockbox-arm/bin/arm-elf-eabi-

solids.c: solids.py solids.h
	python3 solids.py $@

include $(SDK)/eapp.mk

COPYING.GPL: $(LAB)/COPYING
	cp $< $@
COPYING.EAPP-SDK: $(SDK)/LICENSE-MIT
	cp $< $@

include ../../games/release.mk
