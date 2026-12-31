# SPDX-License-Identifier: GPL-3.0-or-later
CXXFLAGS ?= -O2
FLAGS = -std=c++17 -Wall -Wextra -Wpedantic -Werror -Isrc -Iinclude $(CXXFLAGS)
HEADERS = $(wildcard src/*.hpp include/infiltratr/*.h include/infiltratr/*.hpp)
PROVIDERS ?= /System/Resources/DataTypes/Images

.PHONY: all check clean
all: build/image-viewer

build/image-viewer: src/viewer.cpp src/image.cpp $(HEADERS)
	@mkdir -p build
	$(CXX) $(FLAGS) src/viewer.cpp src/image.cpp -o $@ $$(pkg-config --cflags --libs gtk+-3.0) -ldl

build/providers: tests/providers.cpp src/image.cpp $(HEADERS)
	@mkdir -p build
	$(CXX) $(FLAGS) tests/providers.cpp src/image.cpp -o $@ -ldl

check: build/providers
	bash tests/real-images.sh
	./build/providers "$(PROVIDERS)"

clean:
	rm -rf build dist

build/picker: tests/picker.cpp src/image.cpp $(HEADERS)
	@mkdir -p build
	$(CXX) $(FLAGS) tests/picker.cpp src/image.cpp -o $@ $$(pkg-config --cflags --libs gtk+-3.0) -ldl
