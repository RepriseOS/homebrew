PORT := $(abspath $(dir $(lastword $(MAKEFILE_LIST))))
GAME ?= sonic-unleashed
PROFILE ?= 0
EMBED := $(PORT)/build/core
ROOT := $(realpath $(PORT)/../../..)
LAB ?= $(abspath $(ROOT)/../osos-lab)
SDK ?= $(LAB)/eapp-sdk
CROSS_COMPILE ?= $(LAB)/toolchains/rockbox-arm/bin/arm-elf-eabi-
export LAB SDK CROSS_COMPILE

.PHONY: all release test
all release: $(EMBED)/.ready
	MAKEFLAGS= MFLAGS= python3 $(PORT)/package.py $(GAME) $@ --profile $(PROFILE) $(if $(JAVA_HEAP_KIB),--java-heap-kib $(JAVA_HEAP_KIB))

$(EMBED)/.ready: Dockerfile arm926.patch build-core.sh preverify.py compact_bank.py platform/music.h platform/renderer.h $(wildcard platform/*.inc)
	mkdir -p "$(EMBED)"
	docker build --platform linux/amd64 -t reprise-phoneme-core .
	docker run --rm --platform linux/amd64 -v "$(PORT):/port:ro" -v "$(EMBED):/out" reprise-phoneme-core
	touch "$@"

$(EMBED)/render-midi: audio/render.c $(EMBED)/.ready
	docker run --rm --platform linux/amd64 --entrypoint sh -v "$(PORT):/port:ro" -v "$(EMBED):/out" reprise-phoneme-core -ec '\
	    media=/source/runtime/midp/src/media-sdl/reference/native; \
	    cc -O2 -I"$$media/fkaudio" -I"$$media/tinysoundfont" /port/audio/render.c \
	    "$$media/fkaudio/fka_song.c" "$$media/fkaudio/fka_eas.c" "$$media/tinysoundfont/tsf_impl.c" -lm -o /out/render-midi'

test:
	python3 tests/frame_times.py
	python3 tests/test_resources.py
	python3 tests/test_graphics.py
	@mkdir -p build
	$(CC) -std=c11 -Wall -Wextra -Werror -Iplatform tests/pacing.c -o build/test-pacing
	build/test-pacing
	$(CC) -std=c11 -Wall -Wextra -Werror -I$(SDK) tests/display.c phoneme_display.c -o build/test-display
	build/test-display
	$(CC) -std=c11 -Wall -Wextra -Werror -Iplatform tests/renderer.c platform/renderer.c -o build/test-renderer
	build/test-renderer
	$(CC) -std=c11 -Wall -Wextra -Werror -I$(SDK) -Iplatform tests/music.c platform/music.c -o build/test-music
	build/test-music
