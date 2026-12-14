# SPDX-License-Identifier: GPL-3.0-only
LAB ?= $(abspath ../osos-lab)
SDK ?= $(LAB)/eapp-sdk

GAME_PACKAGES := $(patsubst %/Makefile,%,$(shell grep -l 'eapp\.mk' games/*/Makefile))
APP_PACKAGES := $(patsubst %/Makefile,%,$(shell grep -l 'eapp\.mk' apps/*/Makefile))

.PHONY: check
check:
	@set -e; for package in $(GAME_PACKAGES); do \
	    python3 "$(SDK)/credits.py" check --kind game "$$package/credits.toml"; \
	done
	@set -e; for package in $(APP_PACKAGES); do \
	    python3 "$(SDK)/credits.py" check --kind app "$$package/credits.toml"; \
	done
	SDK="$(abspath $(SDK))" python3 games/j2me/phoneme/package.py --check-credits

# NOTICE, LICENSE and COPYING.* beside each package are generated from its
# credits. `make credits` writes them; `make check-written-credits` fails when
# one differs.
.PHONY: credits check-written-credits
credits check-written-credits: flag = $(if $(filter check-written-credits,$@),--check)
credits check-written-credits:
	@set -e; for package in $(GAME_PACKAGES); do \
	    python3 "$(SDK)/credits.py" write --kind game \
	        --name "$$(sed -n 's/^NAME := //p' $$package/Makefile)" \
	        --repository "$$(sed -n 's/^REPOSITORY := //p' $$package/Makefile)" \
	        $(flag) "$$package/credits.toml"; \
	done
	@set -e; for package in $(APP_PACKAGES); do \
	    python3 "$(SDK)/credits.py" write --kind app \
	        --name "$$(sed -n 's/^NAME := //p' $$package/Makefile)" \
	        --repository "$$(sed -n 's/^REPOSITORY := //p' $$package/Makefile)" \
	        $(flag) "$$package/credits.toml"; \
	done
	SDK="$(abspath $(SDK))" python3 games/j2me/phoneme/package.py \
	    $(if $(flag),--check-written-credits,--write-credits)
