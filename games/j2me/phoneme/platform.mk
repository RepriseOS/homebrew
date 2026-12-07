# The SDK resolves resources relative to the per-game staging directory.
KIND := game
AUTHOR := RepriseOS contributors
LICENSE := GPL-2.0-only
REPOSITORY := https://github.com/RepriseOS/homebrew
ICON := icon.png
HEAP_KIB := 5120
CORE := $(PORT)/build/core
GAMES := $(abspath $(PORT)/../..)
NEWLIB := $(GAMES)/doom/build/newlib/arm-elf-eabi/newlib
FILES := game.jar midlet.txt heap.txt NOTICE COPYING.phoneME COPYING.IJG COPYING.SSLeay COPYING.NEWLIB COPYING.EAPP-SDK resources.pak $(EXTERNAL_RESOURCES)
SOURCES := host.c phoneme_display.c switch.c module.c controls.c bindings.c
MODULES := midp
midp_SOURCES := imports.c game.c system.c renderer.c files.c resources.c $(if $(filter 1,$(SOUND)),music.c) newlib_glue.c pcsl_network.c pcsl_socket.c pcsl_serversocket.c pcsl_datagram.c
vpath %.c $(PORT)/platform $(CORE)/network $(PORT) $(SDK)/runtime
EXTRA_CFLAGS := -I$(PORT) -I$(PORT)/platform -I$(SDK)/runtime -I$(CORE)/inc \
    -I$(NEWLIB)/targ-include -I$(GAMES)/doom/vendor/newlib/newlib/libc/include -D_DEFAULT_SOURCE -Wno-unused-parameter
ifeq ($(SOUND),1)
FILES += music.pcm
MIDP_LIB := $(CORE)/midp.a
EXTRA_CFLAGS += -DPHONE_MEDIA
EXTRA_LDFLAGS := -Wl,--undefined=ipod_audio_start
AUDIO_IMPORTS := ipod_audio_start ipod_audio_stop
else
MIDP_LIB := $(CORE)/midp-silent.a
endif
ifeq ($(PROFILE),1)
SOURCES += timing.c
midp_SOURCES += timing_calls.c exceptions.c
TIMED_CALLS := _ZN11JVMCompiler7compileEP9JVMMethodi _ZN13JVMObjectHeap7collectEj _ZN13JVMObjectHeap12full_collectEv $(if $(filter 1,$(SOUND)),fka_player_start) eapp_file_read eapp_file_seek eapp_data_write
TIMED_CALLS += _ZN12JVMThrowable17print_stack_traceEv JVMSPI_PrintRaw
EXTRA_CFLAGS += -DPHONE_TIMING
endif
include $(SDK)/eapp.mk

$(EAPP_OBJECTS) $(EAPP_ALL_MODULE_OBJECTS): $(PORT)/platform.mk $(OUT)/settings.txt

$(OUT)/archive_index.h: game.jar $(PORT)/archive_index.py
	python3 $(PORT)/archive_index.py $< $@

$(OUT)/modules/midp/files.c.o: $(OUT)/archive_index.h
$(OUT)/modules/midp/resources.c.o: $(OUT)/resource_index.h $(OUT)/graphics_index.h
$(OUT)/modules/midp/resources.c.o $(OUT)/modules/midp/files.c.o: EAPP_CFLAGS += -I$(OUT)

$(OUT)/app/module.c.o: EAPP_CFLAGS += -Deapp_alloc=ipod_module_alloc -Deapp_free=ipod_module_free -Deapp_logf=ipod_loader_log
LIBS := $(MIDP_LIB) $(CORE)/jvm.a $(wildcard $(CORE)/libpcsl*.a) $(NEWLIB)/libc.a $(NEWLIB)/libm.a
WRAPPED := memcpy memset memcmp memmove __aeabi_uidiv __aeabi_uidivmod __aeabi_idiv __aeabi_idivmod __aeabi_idiv0 __aeabi_ldiv0 $(AUDIO_IMPORTS) $(TIMED_CALLS)
comma := ,
$(OUT)/modules/midp.elf: $(LIBS) $(PORT)/platform/module.ld $(PORT)/platform.mk
	$(CC) $(EAPP_ARCH_FLAGS) $(call EAPP_MODULE_OBJECTS,midp) -Wl,--just-symbols=$(OUT)/$(ID).elf \
	    -Wl,--start-group $(LIBS) -lgcc -Wl,--end-group -nostdlib $(foreach f,$(WRAPPED),-Wl$(comma)--wrap=$(f)) \
	    -Wl,--defsym,__aeabi_unwind_cpp_pr0=0,--defsym,_setjmp=setjmp,-T,$(PORT)/platform/module.ld,--gc-sections,--emit-relocs,--pic-veneer \
	    -Wl,-Map,$(@:.elf=.map) -o $@

include $(GAMES)/release.mk
