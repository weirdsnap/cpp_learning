CXX      := g++
CXXFLAGS := -std=c++17 -Wall -Wextra
DOCTEST  := -I ../../third_party/doctest

.PHONY: all test clean

all: dclp.out dclp_test.out

dclp.out: dclp.cpp
	$(CXX) $(CXXFLAGS) -O2 -o $@ $< -lpthread

dclp_test.out: dclp_test.cpp
	$(CXX) $(CXXFLAGS) -O2 $(DOCTEST) -o $@ $< -lpthread

test: dclp_test.out
	./dclp_test.out

clean:
	rm -f dclp.out dclp_test.out
