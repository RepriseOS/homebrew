# SPDX-License-Identifier: GPL-3.0-only
ID := dice
NAME := Dice
VERSION := 1.0
AUTHOR := RepriseOS contributors
REPOSITORY := https://github.com/RepriseOS/homebrew
KIND := app
SOURCES := main.c dice.c solids.c
ICON := icon.png
HEAP_KIB := 320
LAB ?= $(abspath $(realpath .)/../../../osos-lab)
SDK ?= $(LAB)/eapp-sdk
CROSS_COMPILE ?= $(LAB)/toolchains/rockbox-arm/bin/arm-elf-eabi-

solids.c: solids.py solids.h
	python3 solids.py $@

include $(SDK)/eapp.mk

include ../../games/release.mk
