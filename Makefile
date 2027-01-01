# SPDX-License-Identifier: GPL-3.0-or-later
CXXFLAGS ?= -O2
FLAGS = -std=c++17 -pthread -Wall -Wextra -Wpedantic -Werror -Isrc -Iinclude $(CXXFLAGS)
SOURCES = $(wildcard src/*.cpp)
HEADERS = $(wildcard src/*.hpp include/infiltratr/*.h include/infiltratr/*.hpp include/infiltratr/*/*.hpp)

.PHONY: all clean
all: build/image-viewer

build/image-viewer: $(SOURCES) $(HEADERS) VERSION Makefile
	@mkdir -p build
	$(CXX) $(FLAGS) -DVIEWER_VERSION='"$(shell cat VERSION)"' $(SOURCES) -o $@ -ldl

clean:
	rm -rf build dist
