CC ?= cc
LDLIBS ?= -lz
CFLAGS ?= -O2 -Wall -Wextra -Werror -std=c99

all: istool

istool: istool.c
	$(CC) $(CFLAGS) -o $@ istool.c $(LDLIBS)

clean:
	rm -f istool

.PHONY: all clean
