.PHONY: all clean test integration-test verification-test reference-test reference-test-quick rank-paths-test

CXX = g++
CXXFLAGS= -g -Wall -Wno-unused-function -std=c++17 -O2
ARCH?= native
INCLUDES-PATH?=../src
INCLUDES=							-I$(INCLUDES-PATH)/include -L$(INCLUDES-PATH)/lib
LIBS=									-lz -lsdsl -ldivsufsort -ldivsufsort64
GTEST= googletest/googletest
SRC= ../src
LIBSAIS= $(SRC)/libsais/libsais.o $(SRC)/libsais/libsais64.o

CC?= cc
include $(SRC)/openmp.mk
ifneq ($(OPENMP_CFLAGS),)
CXXFLAGS+= -DLIBSAIS_OPENMP
endif


all: test integration-test verification-test

test: fmsi-test
	./fmsi-test

integration-test: ./integration_test.sh
	$(MAKE) -C ..
	./integration_test.sh

verification-test: ./verify.py
	$(MAKE) -C ..
	python3 verify.py data/GCF_009858895.2_ASM985889v3_genomic.fna.ms.k13 --num_queries=100 --k=13 --streaming_length=50
	python3 verify.py data/GCF_test2_ones.fna.ms.k31 --num_queries=100 --k=31 --streaming_length=60 --optimize=True
	python3 verify.py data/GCF_009858895.2_ASM985889v3_genomic.fna.ms.k13 --k=13 --hashes=True

# Every answer of FMSI 2 (and of the engine of FMSI 1) against an independent enumeration of canonical
# k-mers, on small generated masked superstrings (reference_test.py): about four minutes, or half an hour in full.
reference-test-quick: ./reference_test.py
	$(MAKE) -C ..
	./reference_test.py --quick --legacy

reference-test: ./reference_test.py
	$(MAKE) -C ..
	./reference_test.py --legacy

# The rank of a block in every version this machine runs (rank_paths_test.cpp), each compiled for -march=$(ARCH):
# the one it selects (NEON, AVX2 or words), the word-wise one and the portable one, the first two for cache lines
# of 64 and of 128 bytes (FMSI2_CACHE_LINE). Some seconds.
rank-paths-test: rank_paths_test.cpp $(SRC)/rank2.h $(SRC)/parallel.h
	for flags in "" -DFMSI2_NO_AVX2 -DFMSI2_WORDS -DFMSI2_SCALAR; do for line in 64 128; do \
		if [ "$$flags" = -DFMSI2_SCALAR ] && [ $$line = 128 ]; then continue; fi; \
		$(CXX) $(CXXFLAGS) -march=$(ARCH) $$flags -DFMSI2_CACHE_LINE=$$line rank_paths_test.cpp -pthread \
			-o rank-paths-test && ./rank-paths-test || exit 1; \
	done; done

fmsi-test: $(filter-out rank_paths_test.cpp,$(wildcard *.cpp)) $(wildcard *.h *.hpp) gtest-all.o $(wildcard $(SRC)/*.cpp $(SRC)/*.h) $(SRC)/QSufSort.c $(LIBSAIS) $(OPENMP_SETTING)
	$(CXX) $(CXXFLAGS) -I $(GTEST)/include $(INCLUDES) main.cpp $(SRC)/QSufSort.c $(LIBSAIS) gtest-all.o -pthread -o $@ $(LIBS) $(OPENMP_LIBS)

$(LIBSAIS):
	$(MAKE) -C $(SRC) $(LIBSAIS:$(SRC)/%=%)

gtest-all.o: $(GTEST)/src/gtest-all.cc
	$(CXX) $(CXXFLAGS) -isystem $(GTEST)/include -I $(GTEST)/include -I $(GTEST) -DGTEST_CREATE_SHARED_LIBRARY=1 -c -pthread $(GTEST)/src/gtest-all.cc -o $@

clean:
	rm -f fmsi-test rank-paths-test
	rm -f gtest-all.o
