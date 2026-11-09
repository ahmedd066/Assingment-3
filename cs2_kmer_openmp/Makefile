CC=gcc
CFLAGS=-O3 -fopenmp

all: serial

serial: serial.c
	$(CC) $(CFLAGS) serial.c -o serial

clean:
	rm -f serial
