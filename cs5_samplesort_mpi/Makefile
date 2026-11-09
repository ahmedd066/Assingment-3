MPICC = mpicc
MPICXX = mpicxx
CFLAGS = -O3 -Wall
CXXFLAGS = -O3 -Wall

TARGETS = cs5_samplesort pingpong serial

all: $(TARGETS)

cs5_samplesort: main.c
	$(MPICC) $(CFLAGS) main.c -o cs5_samplesort -lm

pingpong: pingpong.c
	$(MPICC) $(CFLAGS) pingpong.c -o pingpong

serial: serial.cpp
	$(MPICXX) $(CXXFLAGS) serial.cpp -o serial

clean:
	rm -f $(TARGETS) *.csv *.png
