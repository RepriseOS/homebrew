RELEASE_OUT ?= $(OUT)/release
RELEASE_FILES ?= $(FILES)
RELEASE_ROOT := Reprise/$(if $(filter app,$(KIND)),Apps,Games)

.PHONY: release
release: $(OUT)/$(ID).image $(ICON) $(RELEASE_FILES) $(NAMES) $(EAPP_CREDITS_FILES) \
		$(EAPP_PICTURE_FILES) $(SDK)/eapp_package.py $(SDK)/credits.py $(EAPP_MODULE_ELFS)
	@set -e; for format in file folder; do \
	    out="$(RELEASE_OUT)"; \
	    if [ "$$format" = folder ]; then out="$$out/$(RELEASE_ROOT)"; fi; \
	    python3 $(SDK)/eapp-pack --format "$$format" --kind $(KIND) --id $(ID) --name "$(NAME)" \
	    $(if $(NAMES),--names $(NAMES)) --version "$(VERSION)" \
	    $(call eapp_field,author,AUTHOR) $(call eapp_field,repository,REPOSITORY) \
	    --credits $(CREDITS) \
	    --image $< --icon $(ICON) --symbols $(EAPP_SYMBOLS) \
	    --heap-kib $(HEAP_KIB) --out "$$out" $(EAPP_PICTURES) \
	    $(if $(strip $(MODULES)),--elf $(OUT)/$(ID).elf --prefix $(CROSS_COMPILE) \
	        $(foreach m,$(MODULES),--module $(m) $(OUT)/modules/$(m).elf)) -- $(RELEASE_FILES); \
	done
	cd "$(RELEASE_OUT)" && zip -q -r - "$(RELEASE_ROOT)/$(ID)" > "$(ID).zip"
