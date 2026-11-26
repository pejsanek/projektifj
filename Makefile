CC=gcc
CFLAGS=-Wall -Wextra -pedantic -std=c11

SRC=$(wildcard *.c)
OBJ=$(SRC:%.c=%.o)
EXE=ifjc

all: release

debug: CFLAGS += -g
debug: $(EXE)

remake: clean debug
.NOTPARALLEL: remake

release: CFLAGS += -O2 -DNDEBUG
release: $(EXE)

clean:
	rm -f $(OBJ) $(EXE) $(EXE).exe

$(EXE): $(OBJ)
	$(CC) -o $@ $^

%.o: %.c
	$(CC) $(CFLAGS) -c -o $@ $<