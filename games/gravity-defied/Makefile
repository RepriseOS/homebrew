LAB ?= $(abspath $(realpath .)/../../../osos-lab)
OUT ?= build
WORK := $(OUT)/work
NANO := $(WORK)/nanojava
GDTR := $(WORK)/gdtr
GAME_CLASSES := Micro a m

patches = $(sort $(wildcard patches/$(1)/*.patch))
# macOS make has one-second timestamps. Include names and contents so even
# an immediate edit or removal starts again from the pinned input.
patch_id = $(shell shasum -a 256 $(call patches,$(1)) </dev/null | shasum -a 256 | cut -d' ' -f1)
NANO_STAMP := $(NANO)/.patched-$(shell shasum -a 256 ../j2me/patches/*.patch | shasum -a 256 | cut -d' ' -f1)
BYTECODE_STAMP := $(GDTR)/.patched-$(call patch_id,gdtr)

all release: $(NANO_STAMP) $(BYTECODE_STAMP)
	$(MAKE) $(if $(wildcard $(WORK)/.rebuild),-B) -C "$(WORK)" -f "$(CURDIR)/tools/eapp.mk" PORT="$(CURDIR)" $@
	@rm -f "$(WORK)/.rebuild"

.PHONY: all release inputs clean
.DELETE_ON_ERROR:

inputs:
	@$(MAKE) -C ../j2me inputs
	@sh tools/fetch.sh

../j2me/vendor/nano.tar.gz vendor/gdtr.jar: | inputs
	@test -f "$@"

apply_patches = set -e; for p in $(filter %.patch,$^); do patch -f -F 0 -p1 -d "$(@D)" < "$$p"; done

$(NANO_STAMP): ../j2me/vendor/nano.tar.gz $(sort $(wildcard ../j2me/patches/*.patch)) Makefile
	rm -rf "$(@D)"
	mkdir -p "$(@D)"
	tar -xzf "$<" -C "$(@D)" --strip-components=1
	$(apply_patches)
	touch "$@" "$(WORK)/.rebuild"

TOOLKIT := $(abspath ../j2me)
BYTECODE_DIR := $(GDTR)
BYTECODE_CLASSES := $(GAME_CLASSES)
BYTECODE_JAR := vendor/gdtr.jar
BYTECODE_PATCHES := $(call patches,gdtr)
include ../j2me/bytecode.mk

clean:
	rm -rf "$(WORK)" "$(OUT)/app" "$(OUT)/runtime" "$(OUT)/gravity-defied" \
	    "$(OUT)/release" "$(OUT)/gravity-defied.elf" "$(OUT)/gravity-defied.eapp" "$(OUT)/gravity-defied.map"

.PHONY: test
test: $(NANO_STAMP)
	$(CC) -std=c11 -Wall -Wextra -Werror -I../j2me/src -I$(NANO)/src \
	    -I$(LAB)/eapp-sdk -I$(LAB)/eapp-sdk/firmware \
	    tests/saves.c ../j2me/src/saves.c -o "$(WORK)/test-saves"
	"$(WORK)/test-saves"
