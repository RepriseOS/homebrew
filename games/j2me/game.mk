GAME := $(notdir $(CURDIR))
JAR_FILE ?= game.jar

.PHONY: all release test inputs clean
all release test:
	$(MAKE) -C ../j2me/phoneme GAME=$(GAME) $@

inputs:
	@mkdir -p vendor
	@set -eu; . ../j2me/tools/fetch.sh; fetch "$(JAR_FILE)" "$(JAR_URL)" "$(JAR_SHA256)"

clean:
	rm -rf build/phoneme build/phoneme-timing build/release/$(GAME).eapp build/release/$(GAME).zip
