CXX ?= c++
CXXFLAGS ?= -O2 -Wall -Wextra -Wpedantic
SOURCES = planner.cpp mapping.cpp plan.cpp compiler.cpp blocking.cpp execute.cpp
HEADERS = relocation.hpp planner.hpp path.hpp compiler.hpp

all: example

example tests: %: %.cpp $(SOURCES) $(HEADERS)
	$(CXX) -std=c++17 $(CXXFLAGS) $< $(SOURCES) -o $@

example_omp tests_omp: %_omp: %.cpp $(SOURCES) $(HEADERS)
	$(CXX) -std=c++17 $(CXXFLAGS) -fopenmp $< $(SOURCES) -o $@

test: tests
	./tests

test-omp: tests_omp
	OMP_DYNAMIC=FALSE ./tests_omp

clean:
	rm -f example example_omp tests tests_omp

.PHONY: all test test-omp clean
