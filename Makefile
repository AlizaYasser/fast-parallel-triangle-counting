# Makefile - always -O3. OWNER: Aliza.
CXX    ?= g++
MPICXX ?= mpicxx
CXXFLAGS = -std=c++17 -O3 -Wall -Wextra -fopenmp
AVX2   = -mavx2

COMMON = src/common/graph.cpp

all: bin/baseline mpi

bin/baseline: src/baseline/main.cpp src/baseline/counters.h $(COMMON) src/common/graph.h src/common/intersect.h
	@mkdir -p bin
	$(CXX) $(CXXFLAGS) $< $(COMMON) -o $@

# MPI programs (need mpicxx / OpenMPI). Skipped quietly if mpicxx is missing.
mpi:
	@if command -v $(MPICXX) >/dev/null 2>&1; then $(MAKE) --no-print-directory mpi_build; \
	else echo "mpicxx not found: skipping MPI targets (sudo apt install openmpi-bin libopenmpi-dev)"; fi

mpi_build: bin/aop

bin/aop: src/mpi_aop/aop.cpp src/baseline/counters.h $(COMMON) src/common/graph.h src/common/intersect.h
	@mkdir -p bin
	$(MPICXX) $(CXXFLAGS) $< $(COMMON) -o $@

test: bin/baseline
	@bash scripts/test_tiny.sh

clean:
	rm -rf bin *.o

.PHONY: all mpi mpi_build test clean
