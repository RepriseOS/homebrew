# SPDX-License-Identifier: GPL-3.0-only
ID := invadrox
NAME := Invadrox
VERSION := 1.0
AUTHOR := RepriseOS contributors
LICENSE := GPL-3.0-only
REPOSITORY := https://github.com/RepriseOS/homebrew
SOURCES := main.c game.c
ICON := icon.png
IMAGE_PACKS := art
art_IMAGES := background.png aliens.png ships.png bombs.png shield.png ufo.png \
    ufo_explode.png alien_explode.png numbers.png
FILES := shot.wav alien.wav ship.wav ufo.wav march.wav \
    COPYING.GPL COPYING.EAPP-SDK
HEAP_KIB := 448
LAB ?= $(abspath $(realpath .)/../../../osos-lab)
SDK ?= $(LAB)/eapp-sdk
CROSS_COMPILE ?= $(LAB)/toolchains/rockbox-arm/bin/arm-elf-eabi-

# The icon and the sound effects are computed at build time.
icon.png: icon.py aliens.png
	python3 icon.py aliens.png $@

%.wav: sounds.py
	python3 $< $@

include $(SDK)/eapp.mk

COPYING.GPL: $(LAB)/COPYING
	cp $< $@
COPYING.EAPP-SDK: $(SDK)/LICENSE-MIT
	cp $< $@

include ../release.mk
