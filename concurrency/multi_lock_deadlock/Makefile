CXX      := g++
CXXFLAGS := -std=c++17 -Wall -Wextra
DOCTEST  := -I ../../third_party/doctest

.PHONY: all test clean

all: multi_lock_deadlock.out multi_lock_deadlock_test.out

multi_lock_deadlock.out: multi_lock_deadlock.cpp
	$(CXX) $(CXXFLAGS) -o $@ $< -lpthread

multi_lock_deadlock_test.out: multi_lock_deadlock_test.cpp
	$(CXX) $(CXXFLAGS) $(DOCTEST) -o $@ $< -lpthread

test: multi_lock_deadlock_test.out
	./multi_lock_deadlock_test.out

clean:
	rm -f multi_lock_deadlock.out multi_lock_deadlock_test.out
