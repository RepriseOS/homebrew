# SPDX-License-Identifier: GPL-3.0-only
ID := 2048
NAME := 2048
VERSION := 1.0
AUTHOR := RepriseOS contributors
REPOSITORY := https://github.com/RepriseOS/homebrew
SOURCES := main.c game.c
ICON := icon.png
IMAGES := tiles.png
HEAP_KIB := 256
include ../../sdk.mk

# The icon is the 2048 tile of the strip, scaled to 55 x 55.
icon.png: icon.py tiles.png
	python3 icon.py tiles.png $@

include $(SDK)/eapp.mk

include ../release.mk
