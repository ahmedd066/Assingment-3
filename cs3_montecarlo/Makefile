CC     = gcc
CFLAGS = -O3 -Wall -Wextra -fopenmp
LDFLAGS = -lm

all: serial parallel

serial: serial.c
	$(CC) $(CFLAGS) -o serial serial.c $(LDFLAGS)

parallel: parallel.c
	$(CC) $(CFLAGS) -o parallel parallel.c $(LDFLAGS)

run_serial:
	./serial -m 100000000

run_parallel:
	./parallel -m 100000000

run_threads:
	for nt in 1 2 4 8; do \
		./parallel -m 100000000 -nt $$nt; \
	done

run_shared_demo:
	./parallel -m 10000000 -nt 4 -shared

verify:
	@python3 -c "a=float(open('serial_result.txt').read());b=float(open('parallel_result.txt').read());diff=abs(a-b);print('serial=%.6f  parallel=%.6f  diff=%.2e  tol=1e-4  PASS=%s'%(a,b,diff,str(diff<1e-4)))"

clean:
	rm -f serial parallel serial_result.txt parallel_result.txt

.PHONY: all run_serial run_parallel run_threads run_shared_demo verify clean
