.PHONY: all ports
all: ports
ports:
	@set -e; for port in block-breaker-deluxe-2 bounce diamond-rush gravity-defied plants-vs-zombies sonic-unleashed worms-2007; do $(MAKE) -C ../$$port; done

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

