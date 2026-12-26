CXX ?= c++
CXXFLAGS ?= -O2 -Wall -Wextra -Wpedantic
SOURCES = planner.cpp mapping.cpp plan.cpp compiler.cpp blocking.cpp execute.cpp
HEADERS = relocation.hpp planner.hpp path.hpp compiler.hpp

all: example

example tests: %: %.cpp $(SOURCES) $(HEADERS)
	$(CXX) -std=c++17 $(CXXFLAGS) $< $(SOURCES) -o $@


test: tests
	./tests


clean:
	rm -f example tests

.PHONY: all test clean
