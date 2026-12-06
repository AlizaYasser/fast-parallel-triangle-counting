# Makefile - always -O3. OWNER: Aliza.
CXX    ?= g++
MPICXX ?= mpicxx
CXXFLAGS = -std=c++17 -O3 -Wall -Wextra -fopenmp
AVX2   = -mavx2

COMMON = src/common/graph.cpp

all: bin/baseline bin/balance bin/test_avx2 mpi

bin/baseline: src/baseline/main.cpp src/baseline/counters.h $(COMMON) src/common/graph.h src/common/intersect.h
	@mkdir -p bin
	$(CXX) $(CXXFLAGS) $< $(COMMON) -o $@

# MPI programs (need mpicxx / OpenMPI). Skipped quietly if mpicxx is missing.
mpi:
	@if command -v $(MPICXX) >/dev/null 2>&1; then $(MAKE) --no-print-directory mpi_build; \
	else echo "mpicxx not found: skipping MPI targets (sudo apt install openmpi-bin libopenmpi-dev)"; fi

mpi_build: bin/aop bin/anop

PART = src/partition/partition.cpp

bin/aop: src/mpi_aop/aop.cpp src/baseline/counters.h $(COMMON) $(PART) src/partition/partition.h src/common/graph.h src/common/intersect.h
	@mkdir -p bin
	$(MPICXX) $(CXXFLAGS) -DHAVE_PARTITION $< $(COMMON) $(PART) -o $@

# Load-balancing checker (Navaira): ranges and exact work per rank for every scheme, no MPI needed.
bin/balance: src/partition/balance.cpp $(COMMON) $(PART) src/partition/partition.h
	@mkdir -p bin
	$(CXX) $(CXXFLAGS) src/partition/balance.cpp $(COMMON) $(PART) -o $@

# ANOP (Madiha): MPI non-overlapping algorithm + AVX2 intersect.
bin/anop: src/mpi_anop/anop.cpp src/mpi_anop/intersect_avx2.h $(COMMON) src/common/graph.h src/common/intersect.h
	@mkdir -p bin
	$(MPICXX) $(CXXFLAGS) $< $(COMMON) -o $@

bin/test_avx2: src/mpi_anop/test_intersect_avx2.cpp src/mpi_anop/intersect_avx2.h src/common/intersect.h
	@mkdir -p bin
	$(CXX) $(CXXFLAGS) $< -o $@

test: bin/baseline
	@bash scripts/test_tiny.sh

test_avx2: bin/test_avx2
	./bin/test_avx2

test_anop: bin/anop bin/baseline
	@bash scripts/test_anop.sh

clean:
	rm -rf bin *.o

.PHONY: all mpi mpi_build test test_avx2 test_anop clean
