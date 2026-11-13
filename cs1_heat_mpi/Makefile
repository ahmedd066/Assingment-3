CC      = gcc
MPICC   = mpicc
CFLAGS  = -O3 -Wall -Wextra
LDFLAGS = -lm

all: serial parallel verify

serial: serial.c
	$(CC) $(CFLAGS) -o serial serial.c $(LDFLAGS)

parallel: parallel.c
	$(MPICC) $(CFLAGS) -o parallel parallel.c $(LDFLAGS)

verify: verify.c
	$(CC) $(CFLAGS) -o verify verify.c $(LDFLAGS)

run_serial:
	./serial 1024 500 50

run_parallel_1d:
	mpirun -np 4 ./parallel -n 1024 -t 500 -k 50

run_parallel_cart:
	mpirun -np 4 ./parallel -n 1024 -t 500 -k 50 -cart

run_parallel_nonblocking:
	mpirun -np 4 ./parallel -n 1024 -t 500 -k 50 -nonblocking

run_verify:
	./verify serial_output.bin parallel_output.bin 1024

clean:
	rm -f serial parallel verify serial_output.bin parallel_output.bin

.PHONY: all run_serial run_parallel_1d run_parallel_cart run_parallel_nonblocking run_verify clean
