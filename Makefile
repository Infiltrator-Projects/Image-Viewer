# SPDX-License-Identifier: GPL-3.0-or-later
CXXFLAGS ?= -O2
REQUESTER_INCLUDE ?= /usr/include
FLAGS = -std=c++17 -Wall -Wextra -Wpedantic -Werror -Isrc -Iinclude $(CXXFLAGS)
HEADERS = $(wildcard src/*.hpp include/infiltratr/*.h)
PROVIDERS ?= /System/Resources/DataTypes/Images

.PHONY: all check clean
all: build/image-viewer

build/image-viewer: src/viewer.cpp src/image.cpp $(HEADERS)
	@mkdir -p build
	$(CXX) $(FLAGS) -I"$(REQUESTER_INCLUDE)" src/viewer.cpp src/image.cpp -o $@ $$(pkg-config --cflags --libs gtk+-3.0) -ldl

build/providers: tests/providers.cpp src/image.cpp $(HEADERS)
	@mkdir -p build
	$(CXX) $(FLAGS) tests/providers.cpp src/image.cpp -o $@ -ldl

check: build/providers
	./build/providers "$(PROVIDERS)"

clean:
	rm -rf build dist
