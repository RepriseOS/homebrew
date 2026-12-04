LAB ?= $(abspath $(realpath $(PORT))/../../../osos-lab)
SDK := $(LAB)/eapp-sdk
CROSS_COMPILE ?= $(LAB)/toolchains/rockbox-arm/bin/arm-elf-eabi-
NEWLIB ?= $(PORT)/../doom/build/newlib/arm-elf-eabi/newlib
NEWLIB_SRC ?= $(PORT)/../doom/vendor/newlib
EXTRA_CFLAGS += -I$(TOOLKIT)/src -I$(TOOLKIT)/third_party/tjpgd -Inanojava/src -I$(NEWLIB)/targ-include -I$(NEWLIB_SRC)/newlib/libc/include -D_DEFAULT_SOURCE
SOURCES := $(GAME_SOURCES) audio.c jpeg.c tjpgd.c port.c storage.c saves.c newlib_glue.c \
    $(filter-out %/natives_storage.c %/synth.c,$(wildcard nanojava/src/vm/*.c nanojava/src/util/*.c nanojava/src/midp/*.c nanojava/src/audio/*.c))
vpath %.c $(PORT) $(TOOLKIT)/src
vpath tjpgd.c $(TOOLKIT)/third_party/tjpgd
vpath newlib_glue.c $(SDK)/runtime
LDLIBS = -Wl,--start-group $(EAPP_RUNTIME) $(NEWLIB)/libc.a $(NEWLIB)/libm.a -lgcc -Wl,--end-group
ifeq ($(J2ME_FRAME_TIMING),1)
SOURCES += frame_timing.c
EXTRA_CFLAGS += -DJ2ME_FRAME_TIMING
endif
ifeq ($(J2ME_DEEP_PROFILE),1)
SOURCES += profile.c
EXTRA_CFLAGS += -DJ2ME_DEEP_PROFILE
endif
ifeq ($(J2ME_GROWABLE_HEAP),1)
EXTRA_CFLAGS += -DJ2ME_GROWABLE_HEAP
endif
ifdef J2ME_FRAME_BUDGET_MS
EXTRA_CFLAGS += -DJ2ME_FRAME_BUDGET_MS=$(J2ME_FRAME_BUDGET_MS)
endif
ifdef J2ME_JAR_CACHE_KIB
EXTRA_CFLAGS += -DJ2ME_JAR_CACHE_KIB=$(J2ME_JAR_CACHE_KIB)
endif
include $(SDK)/eapp.mk
include $(TOOLKIT)/../release.mk

$(OUT)/app/nanojava/%.c.o: EAPP_CFLAGS += -Wno-unused-parameter -Wno-missing-field-initializers
$(OUT)/app/nanojava/src/audio/synth.c.o: EAPP_CFLAGS += -Wno-implicit-fallthrough
$(OUT)/app/nanojava/src/midp/gfx.c.o: EAPP_CFLAGS += -O2
$(OUT)/app/nanojava/src/vm/interp.c.o: EAPP_CFLAGS += -O2 -fno-strict-aliasing -fwrapv
$(EAPP_OBJECTS): $(PORT)/Makefile $(wildcard nanojava/.patched-*) $(TOOLKIT)/engine.mk $(firstword $(MAKEFILE_LIST))

JAVA ?= $(or $(wildcard /opt/homebrew/opt/openjdk@21/bin/java),java)
ECJ := $(TOOLKIT)/vendor/ecj.jar
CLASSLIB_SRC := $(sort $(shell find nanojava/classlib/src -name '*.java'))
.DELETE_ON_ERROR:

classlib.jar: $(wildcard nanojava/.patched-*) $(CLASSLIB_SRC) $(ECJ) $(TOOLKIT)/engine.mk
	rm -rf classes classlib.tmp.zip
	mkdir classes
	$(JAVA) -jar $(ECJ) -nowarn -1.3 -bootclasspath classes -d classes $(CLASSLIB_SRC)
	(cd classes && zip -qXr ../classlib.tmp.zip .)
	mv classlib.tmp.zip $@

LICENSE.EAPP: $(SDK)/LICENSE-MIT
	cp $< $@
LICENSE.NEWLIB: $(NEWLIB_SRC)/COPYING.NEWLIB
	cp $< $@
LICENSE.NANOJAVA: nanojava/LICENSE
	cp $< $@
