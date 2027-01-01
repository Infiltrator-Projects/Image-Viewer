# SPDX-License-Identifier: GPL-3.0-or-later
CXXFLAGS ?= -O2
FLAGS = -std=c++17 -pthread -Wall -Wextra -Wpedantic -Werror -Isrc -Iinclude $(CXXFLAGS)
SOURCES = $(wildcard src/*.cpp)
HEADERS = $(wildcard src/*.hpp include/infiltratr/*.h include/infiltratr/*.hpp)
PROVIDERS ?= /System/Resources/DataTypes/Images

.PHONY: all check clean
all: build/image-viewer

build/image-viewer: $(SOURCES) $(HEADERS) VERSION
	@mkdir -p build
	$(CXX) $(FLAGS) -DVIEWER_VERSION='"$(shell cat VERSION)"' $(SOURCES) -o $@ $$(pkg-config --cflags --libs gtk+-3.0) -ldl

build/providers: tests/providers.cpp src/image.cpp $(HEADERS)
	@mkdir -p build
	$(CXX) $(FLAGS) tests/providers.cpp src/image.cpp -o $@ -ldl

build/document: tests/document.cpp src/document.cpp src/image.cpp $(HEADERS)
	@mkdir -p build
	$(CXX) $(FLAGS) tests/document.cpp src/document.cpp src/image.cpp -o $@ $$(pkg-config --cflags --libs gtk+-3.0) -ldl

check: build/providers build/document
	bash tests/real-images.sh
	./build/providers "$(PROVIDERS)"
	./build/document "$(PROVIDERS)"

clean:
	rm -rf build dist

build/picker: tests/picker.cpp src/image.cpp $(HEADERS)
	@mkdir -p build
	$(CXX) $(FLAGS) tests/picker.cpp src/image.cpp -o $@ $$(pkg-config --cflags --libs gtk+-3.0) -ldl
