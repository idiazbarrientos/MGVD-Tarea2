CXXFLAGS ?= -O3 -std=c++17 -Wall -Wextra -Wpedantic
PYTHON ?= python3

.PHONY: all test
all: build/mgvd build/pcap2bin

build:
	mkdir -p $@

build/mgvd: src/main.cpp src/cauchy.cpp src/traza.cpp src/cauchy.hpp src/traza.hpp src/exacto.hpp | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(filter %.cpp,$^) $(LDFLAGS) -o $@

build/pcap2bin: src/pcap2bin.cpp | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(filter %.cpp,$^) $(LDFLAGS) -o $@

build/pruebas: tests/pruebas.cpp src/cauchy.cpp src/cauchy.hpp src/exacto.hpp | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -Isrc $(filter %.cpp,$^) $(LDFLAGS) -o $@

test: all build/pruebas
	./build/pruebas
	$(PYTHON) tests/prueba_cli.py ./build/pcap2bin ./build/mgvd
