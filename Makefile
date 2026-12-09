CC = gcc
FLAGS = -Og -g -Wall
LIBFLAGS = -c
INCLUDE = -I. -Iinclude

# make sure bin/ exists before any rule writes into it
$(shell mkdir -p bin)

# DEVS = mem disk cpu
DEVS = mem disk
UTILS = spinlock list string
ALLOCS = slaballocator buddyallocator
FS = mobj vnode svfs namev
SYS = fs-maker
ALL = $(DEVS) $(UTILS) $(ALLOCS) $(FS) 

DEVOBJS = bin/mem.o bin/disk.o
UTILOBJS = bin/spinlock.o bin/list.o bin/string.o
ALLOCOBJS = bin/slab_allocator.o bin/buddy_allocator.o
FSOBJS = bin/mobj.o bin/vnode.o bin/svfs.o bin/namev.o

ALLOBJS = $(DEVOBJS) $(UTILOBJS) $(ALLOCOBJS) $(FSOBJS) 

mem:
	$(CC) $(FLAGS) $(LIBFLAGS) $(INCLUDE) sys/mem/mem.c -o bin/mem.o

disk:
	$(CC) $(FLAGS) $(LIBFLAGS) $(INCLUDE) sys/disk/disk.c -o bin/disk.o

spinlock:
	$(CC) $(FLAGS) $(LIBFLAGS) $(INCLUDE) util/spinlock.c -o bin/spinlock.o

list:
	$(CC) $(FLAGS) $(LIBFLAGS) $(INCLUDE) util/list.c -o bin/list.o

string:
	$(CC) $(FLAGS) $(LIBFLAGS) $(INCLUDE) util/string.c -o bin/string.o

slaballocator:
	$(CC) $(FLAGS) $(LIBFLAGS) $(INCLUDE) src/slab_allocator.c -o bin/slab_allocator.o

buddyallocator:
	$(CC) $(FLAGS) $(LIBFLAGS) $(INCLUDE) src/buddy_allocator.c -o bin/buddy_allocator.o

# ---- file system layer ----
mobj: $(UTILS) $(ALLOCS)
	$(CC) $(FLAGS) $(LIBFLAGS) $(INCLUDE) src/mobj.c -o bin/mobj.o

vnode: $(UTILS) $(ALLOCS)
	$(CC) $(FLAGS) $(LIBFLAGS) $(INCLUDE) src/vnode.c -o bin/vnode.o

svfs: $(DEVS) $(UTILS) $(ALLOCS) mobj vnode
	$(CC) $(FLAGS) $(LIBFLAGS) $(INCLUDE) src/svfs.c -o bin/svfs.o

namev: $(UTILS)
	$(CC) $(FLAGS) $(LIBFLAGS) $(INCLUDE) src/namev.c -o bin/namev.o


empty-iso:
	dd if=/dev/zero of=sys/empty-fs.iso bs=4096 count=161

fs-maker:
	$(CC) $(FLAGS) -o bin/fs-maker sys/fs-maker.c

fs: fs-maker empty-iso
	./bin/fs-maker sys/empty-fs.iso


TESTOBJS = bin/mem.o bin/disk.o bin/spinlock.o bin/list.o bin/string.o \
           bin/slab_allocator.o bin/buddy_allocator.o \
           bin/mobj.o bin/vnode.o bin/svfs.o bin/namev.o

test: mem disk spinlock list string slaballocator buddyallocator mobj vnode svfs namev
	$(CC) $(FLAGS) $(INCLUDE) $(TESTOBJS) test/fs_test.c -o bin/fs_test

run: test fs
	echo "hello from the host" > bin/in.bin
	./bin/fs_test

bin:
	mkdir -p bin

clean:
	rm -f bin/*

all: $(ALL) $(SYS)

.PHONY: $(ALL) $(SYS) empty-iso fs test run clean all