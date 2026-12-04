KIND := game
HEAP_KIB := 5120
ICON := icon.png
FILES := game.jar classlib.jar LICENSE.EAPP LICENSE.NEWLIB LICENSE.NANOJAVA
ifneq ($(wildcard $(PORT)/LICENSE),)
FILES += LICENSE.PORT
endif
override OUT := ..
GAME_SOURCES := $(PORT_SOURCES) bindings.c $(notdir $(wildcard $(PORT)/natives.c)) controls.c nanojava/src/audio/synth.c
EXTRA_CFLAGS := -DJ2ME_SOUND -DPHONE_WIDTH=$(PHONE_WIDTH) -DPHONE_HEIGHT=$(PHONE_HEIGHT) -DJ2ME_LARGE_HEAP -DJAVA_HEAP_BYTES=$(JAVA_HEAP_BYTES)
include $(TOOLKIT)/engine.mk
ifdef PATCH_CLASSES
BYTECODE_DIR := patched
BYTECODE_CLASSES := $(PATCH_CLASSES)
BYTECODE_PATCHES := $(sort $(wildcard $(PORT)/patches/*.patch))
BYTECODE_JAR := $(PORT)/vendor/game.jar
include $(TOOLKIT)/bytecode.mk
endif

ifdef JAR_HELPER
HELPER_CLASS := helper/$(JAR_HELPER).class
$(HELPER_CLASS): $(wildcard $(PORT)/java/*.java) classlib.jar $(ECJ)
	@mkdir -p helper
	$(JAVA) -jar $(ECJ) -nowarn -1.3 -bootclasspath classlib.jar -d helper $(filter %.java,$^)
endif
game.jar: $(PORT)/vendor/game.jar $(HELPER_CLASS) $(BYTECODE_STAMP) $(addprefix $(PORT)/,$(JAR_PREPARE))
ifdef JAR_PREPARE
	python3 $(PORT)/$(JAR_PREPARE) $< $@
else
	cp $< $@
endif
ifdef PATCH_CLASSES
	(cd $(BYTECODE_DIR) && zip -qX "$(abspath $@)" $(addsuffix .class,$(PATCH_CLASSES)))
endif
ifdef JAR_HELPER
	(cd helper && zip -qX "$(abspath $@)" $(JAR_HELPER).class)
endif
icon.png: game.jar $(TOOLKIT)/tools/icon.py
	python3 $(TOOLKIT)/tools/icon.py $< $@

LICENSE.PORT: $(PORT)/LICENSE
	cp $< $@
