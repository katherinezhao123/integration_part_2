CC = gcc
FLAGS = -Og -g -Wall
LIBFLAGS = -c
INCLUDE = -I. -Iinclude

# make sure bin/ exists before any rule writes into it
$(shell mkdir -p bin)

DEVS = mem disk cpu
UTILS = spinlock list string
ALLOCS = slaballocator buddyallocator
FS = mobj vnode svfs namev
PROC = proc kthread sched
SYS = fs-maker
ALL = $(DEVS) $(UTILS) $(ALLOCS) $(FS) $(PROC)

DEVOBJS = bin/mem.o bin/disk.o bin/cpu.o
UTILOBJS = bin/spinlock.o bin/list.o bin/string.o
ALLOCOBJS = bin/slab_allocator.o bin/buddy_allocator.o
FSOBJS = bin/mobj.o bin/vnode.o bin/svfs.o bin/namev.o
PROCOBJS = bin/proc.o bin/kthread.o bin/sched.o

ALLOBJS = $(DEVOBJS) $(UTILOBJS) $(ALLOCOBJS) $(FSOBJS) $(PROCOBJS)

# ---- devices ----
mem:
	$(CC) $(FLAGS) $(LIBFLAGS) $(INCLUDE) sys/mem/mem.c -o bin/mem.o

disk:
	$(CC) $(FLAGS) $(LIBFLAGS) $(INCLUDE) sys/disk/disk.c -o bin/disk.o

# context_setup / context_switch / context_make_active / bios_ctx
cpu:
	$(CC) $(FLAGS) $(LIBFLAGS) $(INCLUDE) sys/cpu/cpu.c -o bin/cpu.o

# ---- utils ----
spinlock:
	$(CC) $(FLAGS) $(LIBFLAGS) $(INCLUDE) util/spinlock.c -o bin/spinlock.o

list:
	$(CC) $(FLAGS) $(LIBFLAGS) $(INCLUDE) util/list.c -o bin/list.o

string:
	$(CC) $(FLAGS) $(LIBFLAGS) $(INCLUDE) util/string.c -o bin/string.o

# ---- allocators ----
# slab stays: buddy_init uses it for its own bookkeeping
slaballocator:
	$(CC) $(FLAGS) $(LIBFLAGS) $(INCLUDE) src/slab_allocator.c -o bin/slab_allocator.o

buddyallocator: mem slaballocator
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

# ---- process layer ----
proc: $(UTILS) $(ALLOCS)
	$(CC) $(FLAGS) $(LIBFLAGS) $(INCLUDE) src/proc.c -o bin/proc.o

kthread: cpu $(UTILS) $(ALLOCS) proc
	$(CC) $(FLAGS) $(LIBFLAGS) $(INCLUDE) src/kthread.c -o bin/kthread.o

sched: cpu $(UTILS) kthread
	$(CC) $(FLAGS) $(LIBFLAGS) $(INCLUDE) src/sched.c -o bin/sched.o

# ---- disk image ----
empty-iso:
	dd if=/dev/zero of=sys/empty-fs.iso bs=4096 count=161

fs-maker:
	$(CC) $(FLAGS) -o bin/fs-maker sys/fs-maker.c

fs: fs-maker empty-iso
	./bin/fs-maker sys/empty-fs.iso

# ---- tests ----
FSTESTOBJS = bin/mem.o bin/disk.o bin/spinlock.o bin/list.o bin/string.o \
             bin/slab_allocator.o bin/buddy_allocator.o \
             bin/mobj.o bin/vnode.o bin/svfs.o bin/namev.o

PROCTESTOBJS = bin/mem.o bin/cpu.o bin/spinlock.o bin/list.o bin/string.o \
               bin/slab_allocator.o bin/buddy_allocator.o \
               bin/proc.o bin/kthread.o bin/sched.o

test: mem disk spinlock list string slaballocator buddyallocator mobj vnode svfs namev
	$(CC) $(FLAGS) $(INCLUDE) $(FSTESTOBJS) test/fs_test.c -o bin/fs_test

boot-test: mem cpu spinlock list string slaballocator buddyallocator proc kthread sched
	$(CC) $(FLAGS) $(INCLUDE) $(PROCTESTOBJS) test/boot_test.c -o bin/boot_test

fork-test: mem cpu spinlock list string slaballocator buddyallocator proc kthread sched
	$(CC) $(FLAGS) $(INCLUDE) $(PROCTESTOBJS) test/fork_test.c -o bin/fork_test

tests: test boot-test fork-test

# ---- run ----
run: test fs
	echo "hello from the host" > bin/in.bin
	./bin/fs_test

run-boot: boot-test
	./bin/boot_test

run-fork: fork-test
	./bin/fork_test

run-all: run run-boot run-fork

bin:
	mkdir -p bin

clean:
	rm -f bin/*

all: $(ALL) $(SYS)

.PHONY: $(ALL) $(SYS) empty-iso fs test boot-test fork-test tests \
        run run-boot run-fork run-all clean all