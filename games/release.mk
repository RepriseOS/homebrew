RELEASE_OUT ?= $(OUT)/release
RELEASE_FILES ?= $(FILES)

.PHONY: release
release: $(OUT)/$(ID).eapp $(ICON) $(RELEASE_FILES) $(EAPP_MODULE_ELFS)
	python3 $(SDK)/eapp-pack --zip --kind $(KIND) --id $(ID) --name "$(NAME)" \
	    --version "$(VERSION)" --image $< --icon $(ICON) --symbols $(EAPP_SYMBOLS) \
	    --heap-kib $(HEAP_KIB) --out "$(RELEASE_OUT)" \
	    $(if $(strip $(MODULES)),--elf $(OUT)/$(ID).elf --prefix $(CROSS_COMPILE) \
	        $(foreach m,$(MODULES),--module $(m) $(OUT)/modules/$(m).elf)) -- $(RELEASE_FILES)
