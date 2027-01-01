# SPDX-License-Identifier: GPL-3.0-or-later
CXXFLAGS ?= -O2
FLAGS = -std=c++17 -pthread -Wall -Wextra -Wpedantic -Werror -Isrc -Iinclude -I$(runtime)/usr/include $(CXXFLAGS)
SOURCES = $(wildcard src/*.cpp)
HEADERS = $(wildcard src/*.hpp include/infiltratr/*.h include/infiltratr/*.hpp)

.PHONY: all clean
all: build/image-viewer

gadtools_rev := 96fd4556b53c2971756e5f7007f692f303a289cd
gadtools := build/gadtools-$(gadtools_rev)
runtime := $(abspath build/runtime-$(gadtools_rev))
libdir := $(runtime)/System/Libraries
shared := $(libdir)/gadtools.so
libs := -L$(libdir) -Wl,-rpath-link,$(libdir),-rpath,/System/Libraries -l:gadtools.so -l:intuition.so

$(gadtools)/.ready:
	@mkdir -p build
	git init --quiet "$(gadtools)"
	git -C "$(gadtools)" fetch --quiet --depth=1 https://github.com/Infiltrator-Projects/GadTools.git "$(gadtools_rev)"
	git -C "$(gadtools)" checkout --quiet --detach FETCH_HEAD
	@test "$$(git -C "$(gadtools)" rev-parse HEAD)" = "$(gadtools_rev)"
	@touch $@

$(shared): $(gadtools)/.ready
	$(MAKE) -C "$(gadtools)" DESTDIR="$(runtime)" install

build/image-viewer: $(SOURCES) $(HEADERS) VERSION $(shared)
	@mkdir -p build
	$(CXX) $(FLAGS) -DVIEWER_VERSION='"$(shell cat VERSION)"' $(SOURCES) -o $@ $(libs) -ldl

clean:
	rm -rf build dist
