CXX      := g++
CXXFLAGS := -std=c++17 -Wall -Wextra
DOCTEST  := -I ../../third_party/doctest

.PHONY: all test clean

all: store_buffer_litmus.out store_buffer_litmus_test.out

store_buffer_litmus.out: store_buffer_litmus.cpp
	$(CXX) $(CXXFLAGS) -O2 -o $@ $< -lpthread

store_buffer_litmus_test.out: store_buffer_litmus_test.cpp
	$(CXX) $(CXXFLAGS) -O2 $(DOCTEST) -o $@ $< -lpthread

test: store_buffer_litmus_test.out
	./store_buffer_litmus_test.out

clean:
	rm -f store_buffer_litmus.out store_buffer_litmus_test.out
