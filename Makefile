CC = gcc
FLAGS = -Og -g -Wall -fcommon -fno-pie -no-pie
LIBFLAGS = -c
INCLUDE = -I. -Iinclude

# make sure bin/ exists before any rule writes into it
$(shell mkdir -p bin)

DEVS = mem disk
UTILS = spinlock list string
ALLOCS = slaballocator buddyallocator
FS = mobj vnode svfs namev
PROC = context proc kthread sched
SYS = fs-maker
ALL = $(DEVS) $(UTILS) $(ALLOCS) $(FS) $(PROC)

DEVOBJS = bin/mem.o bin/disk.o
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
context:
	$(CC) $(FLAGS) $(LIBFLAGS) $(INCLUDE) src/context.c -o bin/context.o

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

kthread: context $(UTILS) $(ALLOCS) proc
	$(CC) $(FLAGS) $(LIBFLAGS) $(INCLUDE) src/kthread.c -o bin/kthread.o

sched: context $(UTILS) kthread
	$(CC) $(FLAGS) $(LIBFLAGS) $(INCLUDE) src/sched.c -o bin/sched.o

# ---- shell binary (runs inside our kernel) ----
# -fno-pie -no-pie:        fixed addresses, so main's address from objdump holds
# -fno-stack-protector:    no canary checks against a TLS slot our threads lack
# -z execstack:            stack may be executable inside the kernel
# -Wl,-Ttext-segment=...:  link away from 0x400000, where the kernel itself sits
# -fcommon:                input.h/exec.h define globals in the header
SHELLBASE = 0x20000000
SHELLFLAGS = -Og -g -Wall -fcommon -fno-pie -no-pie -fno-stack-protector \
             -z execstack -Wl,-Ttext-segment=$(SHELLBASE)
SHELLSRCS = test/shell.c src/input.c src/exec.c util/string.c

shell:
	$(CC) $(SHELLFLAGS) $(INCLUDE) $(SHELLSRCS) -o bin/shell
	@echo "main is at (SHELL_MAIN_ADDR in proc.h):"
	@objdump -d bin/shell | grep '<main>:'

# ---- disk image ----
empty-iso:
	dd if=/dev/zero of=sys/empty-fs.iso bs=4096 count=161

fs-maker:
	$(CC) $(FLAGS) -o bin/fs-maker sys/fs-maker.c

fs: fs-maker empty-iso
	./bin/fs-maker sys/empty-fs.iso

# ---- tests ----
OBJS = bin/mem.o bin/disk.o bin/context.o bin/spinlock.o bin/list.o bin/string.o \
       bin/slab_allocator.o bin/buddy_allocator.o \
       bin/mobj.o bin/vnode.o bin/svfs.o bin/namev.o \
       bin/proc.o bin/kthread.o bin/sched.o

FSOBJS_ONLY = bin/mem.o bin/disk.o bin/spinlock.o bin/list.o bin/string.o \
              bin/slab_allocator.o bin/buddy_allocator.o \
              bin/mobj.o bin/vnode.o bin/svfs.o bin/namev.o

test: mem disk spinlock list string slaballocator buddyallocator mobj vnode svfs namev
	$(CC) $(FLAGS) $(INCLUDE) $(FSOBJS_ONLY) test/fs_test.c -o bin/fs_test

# proc.c reads the shell from the file system, so proc tests link the fs too
objs: $(ALL)

boot-test: objs
	$(CC) $(FLAGS) $(INCLUDE) $(OBJS) test/boot_test.c -o bin/boot_test -ldl

fork-test: objs
	$(CC) $(FLAGS) $(INCLUDE) $(OBJS) test/fork_test.c -o bin/fork_test -ldl

init-test: objs
	$(CC) $(FLAGS) $(INCLUDE) $(OBJS) test/init_test.c -o bin/init_test -ldl

tests: test boot-test fork-test init-test

# ---- run ----
# fresh disk; fs_test also puts bin/shell on it at /shell
run: shell test fs
	echo "hello from the host" > bin/in.bin
	./bin/fs_test

run-boot: boot-test
	./bin/boot_test

run-fork: fork-test
	./bin/fork_test

# init runs the shell from disk; give it one command, then exit
run-init: init-test run
	printf '/bin/echo hello from the shell on disk\nexit\n' | ./bin/init_test

run-all: run-boot run-fork run-init

bin:
	mkdir -p bin

clean:
	rm -f bin/*

all: $(ALL) $(SYS)

.PHONY: $(ALL) $(SYS) empty-iso fs test boot-test fork-test init-test tests objs \
        shell run run-boot run-fork run-init run-all clean all
