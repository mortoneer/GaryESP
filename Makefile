# Native unit tests for the pure-logic modules. No ESP32, PlatformIO, or network needed.
#   make test
CXX ?= c++
CXXFLAGS = -std=c++11 -Wall -Wextra -Wno-unused-parameter -g \
           -Itest/native/stubs -Isrc -Itest/native

TESTS = test/native/test_main.cpp test/native/test_messaging.cpp test/native/test_logic.cpp

.PHONY: test clean
test: build/gary-tests
	./build/gary-tests

build/gary-tests: $(TESTS) $(wildcard src/*.h) $(wildcard test/native/*.h) $(wildcard test/native/stubs/*.h)
	@mkdir -p build
	$(CXX) $(CXXFLAGS) -o $@ $(TESTS)

clean:
	rm -rf build
