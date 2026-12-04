KRAK := $(TOOLKIT)/build/krak2
BYTECODE_STAMP ?= $(BYTECODE_DIR)/.patched-$(shell shasum -a 256 $(BYTECODE_PATCHES) | shasum -a 256 | cut -d' ' -f1)

$(KRAK): $(TOOLKIT)/tools/assembler.sh $(TOOLKIT)/tools/krakatau.lock
	$(MAKE) -C "$(TOOLKIT)" build/krak2

$(BYTECODE_STAMP): $(BYTECODE_JAR) $(KRAK) $(BYTECODE_PATCHES) $(TOOLKIT)/bytecode.mk
	rm -rf "$(@D)"
	mkdir -p "$(@D)/original" "$(@D)/roundtrip"
	unzip -q "$<" $(addsuffix .class,$(BYTECODE_CLASSES)) -d "$(@D)/original"
	@set -e; for name in $(BYTECODE_CLASSES); do \
	    mkdir -p "$(@D)/$$(dirname "$$name")" "$(@D)/roundtrip/$$(dirname "$$name")"; \
	    $(KRAK) dis -r --out "$(@D)/$$name.j" "$(@D)/original/$$name.class"; \
	    $(KRAK) asm --out "$(@D)/roundtrip/$$name.class" "$(@D)/$$name.j"; \
	    cmp "$(@D)/original/$$name.class" "$(@D)/roundtrip/$$name.class"; \
	done
	@set -e; for p in $(BYTECODE_PATCHES); do patch -fs -F 0 -p1 -d "$(@D)" < "$$p"; done
	@set -e; for name in $(BYTECODE_CLASSES); do \
	    $(KRAK) asm --out "$(@D)/$$name.class" "$(@D)/$$name.j"; \
	done
	touch "$@"
