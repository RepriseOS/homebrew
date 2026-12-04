PATCHES := $(sort $(wildcard patches/*.patch))
PATCH_ID := $(shell shasum -a 256 $(PATCHES) | shasum -a 256 | cut -d' ' -f1)
STAMP := build/nanojava/.patched-$(PATCH_ID)

all: $(STAMP)
.PHONY: all inputs
inputs:
	@mkdir -p vendor
	@sh tools/inputs.sh

vendor/nano.tar.gz: | inputs
	@test -f $@

$(STAMP): vendor/nano.tar.gz $(PATCHES) Makefile
	rm -rf build/nanojava
	mkdir -p build/nanojava
	tar -xzf $< --strip-components=1 -C build/nanojava
	@set -e; for p in $(PATCHES); do patch -fs -F 0 -p1 -d build/nanojava < "$$p"; done
	touch $@

.PHONY: ports
ports: all
	@set -e; for port in diamond-rush sonic-unleashed block-breaker-deluxe-2 worms-2007 plants-vs-zombies bounce; do $(MAKE) -C ../$$port; done

vendor/krakatau.tar.gz:
	@mkdir -p vendor
	@sh tools/assembler.sh

build/krak2: vendor/krakatau.tar.gz tools/krakatau.lock
	rm -rf "build/krakatau"
	mkdir -p "build/krakatau"
	tar -xzf "$<" -C "build/krakatau" --strip-components=1
	cp tools/krakatau.lock "build/krakatau/Cargo.lock"
	cargo build --locked --release -j8 --manifest-path "build/krakatau/cli/Cargo.toml" \
	    --target-dir "build/krakatau/target"
	mv "build/krakatau/target/release/krak2" "$@"
	rm -rf "build/krakatau"

