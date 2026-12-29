# SPDX-License-Identifier: GPL-3.0-only
# WineForge-Internal: amd-frame-generation.
# This private PE is explicitly staged with the FSR add-on.
LLVM_MINGW_ROOT ?= $(HOME)/llvm-mingw
OUTPUT ?= amdxc64.dll
.PHONY: all
all:
	"$(LLVM_MINGW_ROOT)/bin/x86_64-w64-mingw32-clang++" -std=c++17 -Wall -Wextra -Werror -O2 -static -shared adapter.cpp -o "$(OUTPUT)" -luuid
