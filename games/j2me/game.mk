PORT := $(CURDIR)
TOOLKIT := $(abspath ../j2me)
JAVA_HEAP_BYTES ?= 4194304
PHONE_WIDTH ?= 320
PHONE_HEIGHT ?= 240
WORK := build/work
.PHONY: all release clean inputs
all release: inputs
	$(MAKE) -C $(TOOLKIT)
	@mkdir -p $(WORK)
	@ln -sfn "$(TOOLKIT)/build/nanojava" $(WORK)/nanojava
	$(MAKE) -C $(WORK) -f "$(TOOLKIT)/package.mk" PORT="$(PORT)" TOOLKIT="$(TOOLKIT)" ID="$(ID)" NAME="$(NAME)" VERSION="$(VERSION)" JAR_PREPARE="$(JAR_PREPARE)" PATCH_CLASSES="$(PATCH_CLASSES)" JAR_HELPER="$(JAR_HELPER)" JAVA_HEAP_BYTES="$(JAVA_HEAP_BYTES)" PHONE_WIDTH="$(PHONE_WIDTH)" PHONE_HEIGHT="$(PHONE_HEIGHT)" $@

inputs:
	@mkdir -p vendor
	@sh -ec '. "$(TOOLKIT)/tools/fetch.sh"; fetch game.jar "$(JAR_URL)" "$(JAR_SHA256)"'
clean:
	rm -rf build
