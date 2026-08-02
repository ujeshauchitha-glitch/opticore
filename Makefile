CXX ?= g++
CXXFLAGS := -std=c++17 -O2 -Wall -Wextra \
            -Icore/include -Ialgorithms/include

.PHONY: all demo test clean

all: demo test

demo: examples/demo.cpp
	$(CXX) $(CXXFLAGS) $< -o demo

test: tests/test_core.cpp
	$(CXX) $(CXXFLAGS) $< -o test_core
	./test_core

clean:
	rm -f demo test_core *.ppm
