CC ?= cc
CFLAGS ?= -O2 -Wall -Wextra -Wpedantic

.PHONY: all test bench bench-dag clean
all: test_relocate

test_relocate: relocate.c relocate_reference.c test_relocate.c relocate.h
	$(CC) $(CPPFLAGS) $(CFLAGS) -std=c11 $(LDFLAGS) $(filter %.c,$^) $(LDLIBS) -o $@

bench_relocate_dag: override CPPFLAGS += -DIR_MAX_REVERSE_WAVES=0
bench_relocate bench_relocate_dag: relocate.c relocate_reference.c bench_relocate.c relocate.h
	$(CC) $(CPPFLAGS) $(CFLAGS) -std=c11 $(LDFLAGS) $(filter %.c,$^) $(LDLIBS) -o $@

test: test_relocate
	./test_relocate

bench: bench_relocate
	./bench_relocate

bench-dag: bench_relocate_dag
	./bench_relocate_dag

clean:
	$(RM) test_relocate bench_relocate bench_relocate_dag
