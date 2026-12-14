CC      = gcc
CFLAGS  = -std=c11 -O2 -Wall -Wextra -Wpedantic
BISON   = bison
FLEX    = flex

# the generated scanner and parser are not -Wpedantic clean, so only our code gets it
GEN_CFLAGS = -std=c11 -O2 -Wall -Wno-unused-function -D_POSIX_C_SOURCE=200809L

all: minidsl

minidsl.tab.c minidsl.tab.h: minidsl.y
	$(BISON) -d -v minidsl.y

lex.yy.c: minidsl.l
	$(FLEX) minidsl.l

support.o: support.c support.h minidsl.tab.h
	$(CC) $(CFLAGS) -Werror -c support.c

minidsl.tab.o: minidsl.tab.c support.h
	$(CC) $(GEN_CFLAGS) -c minidsl.tab.c

lex.yy.o: lex.yy.c support.h
	$(CC) $(GEN_CFLAGS) -c lex.yy.c

minidsl: support.o minidsl.tab.o lex.yy.o
	$(CC) $(LDFLAGS) -o $@ $^

SAN = -g -O1 -fsanitize=address,undefined -fno-omit-frame-pointer
asan:
	$(MAKE) clean
	$(MAKE) CFLAGS="$(CFLAGS) $(SAN)" GEN_CFLAGS="$(GEN_CFLAGS) $(SAN)" LDFLAGS="$(SAN)" minidsl

clean:
	rm -f minidsl *.o minidsl.tab.c minidsl.tab.h minidsl.output lex.yy.c

.PHONY: all asan clean
