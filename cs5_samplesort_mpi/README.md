# CS5: Big-Data Sorting — Distributed Sample Sort (MPI)

## Build Commands
make clean && make

## Run Commands
mpirun -np 2 ./pingpong
mpirun --oversubscribe -np 4 ./cs5_samplesort 100000000 0
mpirun --oversubscribe -np 4 ./cs5_samplesort 100000000 1
