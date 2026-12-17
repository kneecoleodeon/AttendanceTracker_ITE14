CC      := gcc
CFLAGS  := -std=c99 -Wall -Wextra -O2 -Iinclude
TARGET  := attendance_tracker

SRCS      := $(wildcard src/*.c)
HDRS      := $(wildcard include/*.h)
TESTS     := $(wildcard tests/test_*.c)
TEST_BINS := $(TESTS:.c=)

.PHONY: all run demo bench test memaudit analyzer sanitize valgrind clean

all: $(TARGET)

$(TARGET): $(SRCS) $(HDRS)
	$(CC) $(CFLAGS) $(SRCS) -o $(TARGET)

run: $(TARGET)
	./$(TARGET)

demo: $(TARGET)
	./$(TARGET) --demo

bench: $(TARGET)
	./$(TARGET) --bench

tests/test_record: tests/test_record.c src/data_gen.c src/search.c src/sort.c src/hash.c $(HDRS)
	$(CC) $(CFLAGS) tests/test_record.c src/data_gen.c src/search.c src/sort.c src/hash.c -o $@

tests/test_search: tests/test_search.c src/search.c src/data_gen.c src/sort.c src/hash.c $(HDRS)
	$(CC) $(CFLAGS) tests/test_search.c src/search.c src/data_gen.c src/sort.c src/hash.c -o $@

tests/test_sort: tests/test_sort.c src/sort.c src/data_gen.c src/search.c src/hash.c $(HDRS)
	$(CC) $(CFLAGS) tests/test_sort.c src/sort.c src/data_gen.c src/search.c src/hash.c -o $@

tests/test_hash: tests/test_hash.c src/hash.c src/data_gen.c src/search.c src/sort.c $(HDRS)
	$(CC) $(CFLAGS) tests/test_hash.c src/hash.c src/data_gen.c src/search.c src/sort.c -o $@

tests/test_dc_greedy: tests/test_dc_greedy.c src/dc_greedy.c $(HDRS)
	$(CC) $(CFLAGS) tests/test_dc_greedy.c src/dc_greedy.c -o $@

test: $(TARGET) $(TEST_BINS)
	@for t in $(TEST_BINS); do echo "== $$t"; ./$$t || exit 1; done
	./$(TARGET) --test

memaudit: $(SRCS) $(HDRS) tests/mem_audit.c tests/mem_audit.h
	$(CC) -std=c99 -Wall -Wextra -g -O1 -Iinclude -DUSE_MEM_AUDIT $(SRCS) tests/mem_audit.c -o $(TARGET)_audit

analyzer: $(SRCS) $(HDRS)
	$(CC) -std=c99 -Wall -Wextra -Wpedantic -fanalyzer -fsyntax-only -Iinclude $(SRCS)

sanitize: $(SRCS) $(HDRS)
	$(CC) -std=c99 -Wall -Wextra -g -O1 -Iinclude -fsanitize=address,undefined -fno-omit-frame-pointer $(SRCS) -o $(TARGET)_san

valgrind: $(TARGET)
	valgrind --leak-check=full --show-leak-kinds=all --track-origins=yes ./$(TARGET) --test

clean:
	rm -f $(TARGET) $(TARGET)_audit $(TARGET)_san $(TARGET)_ubsan *.exe $(TEST_BINS) tests/*.exe test_record_tmp.txt
