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

# build the shell, then record where its main ended up. this is the same
# number `objdump -d bin/shell | grep '<main>:'` prints
shell:
	$(CC) $(SHELLFLAGS) $(INCLUDE) $(SHELLSRCS) -o bin/shell
	nm bin/shell | awk '$$3 == "main" { print "#define SHELL_MAIN_ADDR 0x" $$1 "UL" }' > include/shell_addr.h
	@cat include/shell_addr.h

shell-addr: shell
	objdump -d bin/shell | grep '<main>:'

elfloader:
	$(CC) $(FLAGS) $(LIBFLAGS) $(INCLUDE) src/elf_loader.c -o bin/elf_loader.o

procshell: shell elfloader
	$(CC) $(FLAGS) $(LIBFLAGS) $(INCLUDE) src/proc_shell.c -o bin/proc_shell.o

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

PROCTESTOBJS = bin/mem.o bin/context.o bin/spinlock.o bin/list.o bin/string.o \
               bin/slab_allocator.o bin/buddy_allocator.o \
               bin/proc.o bin/kthread.o bin/sched.o

test: mem disk spinlock list string slaballocator buddyallocator mobj vnode svfs namev
	$(CC) $(FLAGS) $(INCLUDE) $(FSTESTOBJS) test/fs_test.c -o bin/fs_test

boot-test: mem context spinlock list string slaballocator buddyallocator proc kthread sched
	$(CC) $(FLAGS) $(INCLUDE) $(PROCTESTOBJS) test/boot_test.c -o bin/boot_test

fork-test: mem context spinlock list string slaballocator buddyallocator proc kthread sched
	$(CC) $(FLAGS) $(INCLUDE) $(PROCTESTOBJS) test/fork_test.c -o bin/fork_test

# writes a host binary onto the svfs disk
install-shell: shell elfloader mem disk spinlock list string slaballocator buddyallocator mobj vnode svfs namev
	$(CC) $(FLAGS) $(INCLUDE) $(FSTESTOBJS) bin/elf_loader.o test/install_shell.c -o bin/install_shell

INITTESTOBJS = $(FSTESTOBJS) bin/context.o bin/proc.o bin/kthread.o bin/sched.o \
               bin/elf_loader.o bin/proc_shell.o

init-test: mem disk context spinlock list string slaballocator buddyallocator \
           mobj vnode svfs namev proc kthread sched elfloader procshell
	$(CC) $(FLAGS) $(INCLUDE) $(INITTESTOBJS) test/init_shell_test.c -o bin/init_test -ldl

tests: test boot-test fork-test init-test

# ---- run ----
run: test fs
	echo "hello from the host" > bin/in.bin
	./bin/fs_test

run-boot: boot-test
	./bin/boot_test

run-fork: fork-test
	./bin/fork_test

# fresh disk with the shell on it at /shell
load-shell: install-shell fs
	./bin/install_shell bin/shell /shell

# init runs the shell from disk; feed it a command and then exit
SHELLINPUT = '/bin/echo hello from the shell on disk\nexit\n'
run-init: init-test load-shell
	printf $(SHELLINPUT) | ./bin/init_test

run-all: run run-boot run-fork run-init

bin:
	mkdir -p bin

clean:
	rm -f bin/* include/shell_addr.h

all: $(ALL) $(SYS)

.PHONY: $(ALL) $(SYS) empty-iso fs test boot-test fork-test tests \
        run run-boot run-fork run-all clean all \
        shell shell-addr elfloader procshell install-shell init-test \
        load-shell run-init