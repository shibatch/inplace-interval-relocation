CC ?= cc
CFLAGS ?= -O2 -Wall -Wextra -Wpedantic
PYTHON ?= python3
THREAD_FLAGS ?= -pthread

.PHONY: all test bench bench-paper clean
all: test_relocate

test_relocate: relocate.c relocate_reference.c test_relocate.c relocate.h
	$(CC) $(CPPFLAGS) $(CFLAGS) -std=c11 $(THREAD_FLAGS) $(LDFLAGS) $(filter %.c,$^) $(LDLIBS) -o $@

bench_relocate: relocate.c relocate_reference.c bench_relocate.c relocate.h
	$(CC) $(CPPFLAGS) $(CFLAGS) -std=c11 $(THREAD_FLAGS) $(LDFLAGS) $(filter %.c,$^) $(LDLIBS) -o $@

test: test_relocate
	./test_relocate

bench: bench_relocate
	./bench_relocate --first-return-builtin

bench-paper: bench_relocate
	$(PYTHON) bench_paper.py --first-return --paper-policy

clean:
	$(RM) test_relocate bench_relocate
