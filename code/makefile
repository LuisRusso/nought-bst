# Nought Binary Search Tree: implementations, tests and benchmarks.
#
#   make            builds the command line drivers, the tests and the
#                   benchmarks for 64-bit pointers
#   make test       runs the randomized differential tests
#   make valgrind   runs the tests under valgrind (memcheck)
#   make bits32     builds the 32-bit versions (needs gcc -m32 support, or
#                   set CC32 to a 32-bit C compiler)
#   make figures    regenerates the TikZ figures of the paper (../overleaf/figures)
#   make clean
#
# Programs are written to bin64/ and bin32/, named PROGRAM-STRUCT-KEY:
#   PROGRAM  difftest | bench
#   STRUCT   ind (indirection tree), clrs (0BST), hyb (hybrid 0BST),
#            splay, rb (red-black tree in C), sorted (sorted array),
#            stdset (std::set), tlx (tlx::btree_set); the last two only
#            for 64 bits
#   KEY      fraction | u32 | u64

CC      ?= gcc
CXX     ?= g++
CC32    ?= gcc -m32
OPT     ?= -O2
CFLAGS  ?= $(OPT) -g -std=gnu11 -Wall -Wextra -Wno-type-limits
CXXFLAGS?= $(OPT) -g -std=c++17 -Wall -Wextra
LDLIBS  ?= -lm

# Use the cachegrind client requests if the header is available
ifneq ($(wildcard /usr/include/valgrind/cachegrind.h),)
CG_FLAGS = -DUSE_CACHEGRIND
endif

KEYS     = fraction u32 u64
CSTRUCTS = ind clrs hyb splay rb sorted
XSTRUCTS = stdset tlx

KEYDEF_fraction = -DKEY_FRACTION
KEYDEF_u32      = -DKEY_U32
KEYDEF_u64      = -DKEY_U64

COMMON = key.c alloc.c pool.c
HDRS   = key.h alloc.h pool.h dict.h indirection.h clrs.h splay.h

SRC_ind    = dict_ind.c indirection.c
SRC_clrs   = dict_clrs.c clrs.c
SRC_hyb    = dict_clrs.c clrs.c splay.c
SRC_splay  = dict_splay.c splay.c
SRC_rb     = dict_rb.c
SRC_sorted = dict_sorted.c
DEF_hyb    = -DHYBRID

PROGS64 = $(foreach p,difftest bench,$(foreach s,$(CSTRUCTS) $(XSTRUCTS),$(foreach k,$(KEYS),bin64/$(p)-$(s)-$(k))))
PROGS32 = $(foreach p,difftest bench,$(foreach s,$(CSTRUCTS),$(foreach k,$(KEYS),bin32/$(p)-$(s)-$(k))))

all: clrs hybrid indirection $(PROGS64)

bits32: $(PROGS32)

# Command line drivers (fractions), used to generate the figures
clrs: clrsmain.c clrs.c $(COMMON) $(HDRS)
	$(CC) $(CFLAGS) -o $@ clrsmain.c clrs.c $(COMMON) $(LDLIBS)

hybrid: clrsmain.c clrs.c splay.c $(COMMON) $(HDRS)
	$(CC) $(CFLAGS) -DHYBRID -o $@ clrsmain.c clrs.c splay.c $(COMMON) $(LDLIBS)

indirection: indmain.c indirection.c $(COMMON) $(HDRS) indConstants.h
	$(CC) $(CFLAGS) -o $@ indmain.c indirection.c $(COMMON) $(LDLIBS)

indConstants.h: indirectionConsts.bc
	bc -l $< > $@

# C structures, 64 and 32 bits
define cprog
bin64/$(1)-$(2)-$(3): $(1).c $$(SRC_$(2)) $$(COMMON) $$(HDRS) indConstants.h | bin64
	$$(CC) $$(CFLAGS) $$(CG_FLAGS) $$(KEYDEF_$(3)) $$(DEF_$(2)) -o $$@ $(1).c $$(SRC_$(2)) $$(COMMON) $$(LDLIBS)
bin32/$(1)-$(2)-$(3): $(1).c $$(SRC_$(2)) $$(COMMON) $$(HDRS) indConstants.h | bin32
	$$(CC32) $$(CFLAGS) $$(CG_FLAGS) $$(KEYDEF_$(3)) $$(DEF_$(2)) -o $$@ $(1).c $$(SRC_$(2)) $$(COMMON) $$(LDLIBS)
endef

# C++ baselines, 64 bits only
define xprog
bin64/$(1)-$(2)-$(3): $(1).c dict_cpp.cpp $$(COMMON) $$(HDRS) | bin64
	$$(CC) $$(CFLAGS) $$(CG_FLAGS) $$(KEYDEF_$(3)) -c -o bin64/$(1)-$(2)-$(3).o $(1).c
	$$(CC) $$(CFLAGS) $$(KEYDEF_$(3)) -c -o bin64/key-$(2)-$(3).o key.c
	$$(CC) $$(CFLAGS) -c -o bin64/alloc-$(2)-$(3).o alloc.c
	$$(CXX) $$(CXXFLAGS) $$(KEYDEF_$(3)) -DDICT_$$(shell echo $(2) | tr a-z A-Z) -Ithird_party/tlx \
	  -o $$@ dict_cpp.cpp bin64/$(1)-$(2)-$(3).o bin64/key-$(2)-$(3).o bin64/alloc-$(2)-$(3).o $$(LDLIBS)
endef

$(foreach p,difftest bench,$(foreach s,$(CSTRUCTS),$(foreach k,$(KEYS),$(eval $(call cprog,$(p),$(s),$(k))))))
$(foreach p,difftest bench,$(foreach s,$(XSTRUCTS),$(foreach k,$(KEYS),$(eval $(call xprog,$(p),$(s),$(k))))))

bin64 bin32:
	mkdir -p $@

test: $(filter bin64/difftest-%,$(PROGS64))
	./run_tests.sh bin64

test32: $(filter bin32/difftest-%,$(PROGS32))
	./run_tests.sh bin32

valgrind: $(filter bin64/difftest-%,$(PROGS64))
	VALGRIND=1 ./run_tests.sh bin64

# Figures of the paper (TikZ), written to ../overleaf/figures
figures: clrs indirection
	mkdir -p ../overleaf/figures
	./indirection t=4 alpha=0.25 < inputs/indirection.txt
	./clrs < inputs/clrs.txt

clean:
	rm -rf bin64 bin32 clrs hybrid indirection *.o

.PHONY: all bits32 test test32 valgrind figures clean
