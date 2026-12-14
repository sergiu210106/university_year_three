CC ?= gcc
CFLAGS ?= -std=c11 -Wall -Wextra -Wpedantic -Werror -O2
LDFLAGS ?=

SOURCES = main.c util.c regular_grammar.c scanner.c pif.c grammar.c \
          first_follow.c ll1_table.c parser.c report.c
HEADERS = util.h regular_grammar.h scanner.h pif.h grammar.h \
          first_follow.h ll1_table.h parser.h report.h unicode_tables.h
OBJECTS = $(SOURCES:.c=.o)
PYTHON ?= python3

minidsl: $(OBJECTS)
	$(CC) $(CFLAGS) -o $@ $(OBJECTS) $(LDFLAGS)

%.o: %.c $(HEADERS)
	$(CC) $(CFLAGS) -c -o $@ $<

asan:
	$(MAKE) clean
	$(MAKE) CFLAGS="-std=c11 -Wall -Wextra -Wpedantic -Werror -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer" LDFLAGS="-fsanitize=address,undefined"

# Regenerates unicode_tables.h with $(PYTHON); never run implicitly, because
# the tables must come from the reference Python's Unicode database.
tables:
	$(PYTHON) gen_unicode_tables.py unicode_tables.h

clean:
	rm -f minidsl $(OBJECTS)

.PHONY: asan clean tables
