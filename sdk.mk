# SPDX-License-Identifier: GPL-3.0-only
sdk_root := $(abspath $(dir $(lastword $(MAKEFILE_LIST)))/../eapp-sdk)
SDK ?= $(sdk_root)
CROSS_COMPILE ?= arm-elf-eabi-
export SDK CROSS_COMPILE
