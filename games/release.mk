RELEASE_FILES ?= $(FILES)

.PHONY: release
release: $(OUT)/$(ID).eapp $(ICON) $(RELEASE_FILES)
	python3 $(SDK)/eapp-pack --zip --kind $(KIND) --id $(ID) --name "$(NAME)" \
	    --version "$(VERSION)" --image $< --icon $(ICON) --symbols $(EAPP_SYMBOLS) \
	    --heap-kib $(HEAP_KIB) --out $(OUT)/release -- $(RELEASE_FILES)
