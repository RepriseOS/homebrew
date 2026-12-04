# Run inside build/work so the SDK packs the two JARs at the package root.
ID := gravity-defied
NAME := Gravity Defied
KIND := game
VERSION := 0.7
HEAP_KIB := 5120
ICON := icon.png
MAGICK ?= magick
FILES := game.jar classlib.jar LICENSE.EAPP LICENSE.NEWLIB LICENSE.NANOJAVA
override OUT := ..
TOOLKIT := $(abspath $(PORT)/../j2me)
GAME_SOURCES := src/main.c
include $(TOOLKIT)/engine.mk
ORIGINAL := $(PORT)/vendor/gdtr.jar
GAME_SRC := $(sort $(shell find "$(PORT)/java" -name '*.java'))
GAME_DIRS := $(shell find "$(PORT)/java" -type d)
game.jar: $(wildcard gdtr/.patched-*) classlib.jar $(ORIGINAL) $(GAME_SRC) $(GAME_DIRS) $(ECJ) $(PORT)/tools/eapp.mk
	rm -rf game-classes
	mkdir game-classes
	$(JAVA) -jar $(ECJ) -nowarn -1.3 -bootclasspath classlib.jar -classpath gdtr:$(ORIGINAL) -d game-classes $(GAME_SRC)
	cp gdtr/*.class game-classes/
	cp $(ORIGINAL) game.tmp.zip
	(cd game-classes && zip -qXr ../game.tmp.zip .)
	mv game.tmp.zip $@

# LCD5 has no alpha. Back the MIDlet's dark pixel art with white.
icon.png: $(ORIGINAL) $(PORT)/tools/eapp.mk
	unzip -p $< ico.png | $(MAGICK) png:- -background white -alpha remove -alpha off \
	    -scale 32x32 -gravity center -extent 55x55 -strip PNG24:$@

