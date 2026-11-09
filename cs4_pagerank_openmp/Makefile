CC = gcc
CFLAGS = -O3 -Wall -fopenmp

TARGETS = serial pull push

all: $(TARGETS)

serial: serial.c graph.h
	$(CC) $(CFLAGS) serial.c -o serial

pull: pull.c graph.h
	$(CC) $(CFLAGS) pull.c -o pull

push: push.c graph.h
	$(CC) $(CFLAGS) push.c -o push

clean:
	rm -f $(TARGETS)
