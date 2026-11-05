CC = gcc
CFLAGS = -Wall -Wextra -pthread -std=gnu11 -O2
LDFLAGS = -lm

SRCS = $(wildcard task*.c)
BINS = $(SRCS:.c=)

all: $(BINS)

task%: task%.c
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

clean:
	rm -f task[0-9] task[0-9][0-9] *.o

.PHONY: all clean
