# CS4: Social Network Analytics — Parallel PageRank (OpenMP)

## Build Commands
make clean && make

## Run Commands
OMP_NUM_THREADS=4 ./pull ../data/web-Google.txt
OMP_NUM_THREADS=4 ./push ../data/web-Google.txt

## Dataset
- SNAP web-Google graph (n = 916,428 nodes, m = 5,105,039 edges)
