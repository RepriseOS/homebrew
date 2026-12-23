PORTS := block-breaker-deluxe-2 bounce crazy-penguin-catapult diamond-rush gangstar-crime-city \
         god-of-war-betrayal gravity-defied plants-vs-zombies pyramid-bloxx sonic-unleashed tower-bloxx worms-2007

.PHONY: all ports
all: ports
ports:
	@set -e; for port in $(filter-out $(SKIP_PORTS),$(PORTS)); do $(MAKE) -C ../$$port; done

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

