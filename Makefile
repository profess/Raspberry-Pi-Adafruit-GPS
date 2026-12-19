CC      ?= gcc
CFLAGS  ?= -O2 -Wall -Wextra -std=c11 -D_DEFAULT_SOURCE
LDLIBS  = -lm

all: gps

gps: gps.o nmea.o
	$(CC) $(CFLAGS) -o $@ $^ $(LDLIBS)

tests/test_nmea: tests/test_nmea.c nmea.c nmea.h
	$(CC) $(CFLAGS) -o $@ tests/test_nmea.c nmea.c $(LDLIBS)

%.o: %.c nmea.h
	$(CC) $(CFLAGS) -c $< -o $@

run: gps
	./gps

test: tests/test_nmea
	./tests/test_nmea

clean:
	rm -f *.o gps tests/test_nmea

.PHONY: all run test clean
