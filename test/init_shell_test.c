#include "kthread.h"
#include "proc.h"
#include "sched.h"
#include "buddy_allocator.h"
#include "proc_shell.h"
#include "svfs.h"
#include <assert.h>
#include <stdio.h>

/*
 * The init process no longer just boots and exits: its one thread runs the
 * shell's main, loaded off the svfs disk. Run `make load-shell` first so
 * /shell exists on the disk.
 */

typedef void (*init_func_t)();
init_func_t init_funcs[] = {
    (init_func_t) mem_init, // memory first: everything below allocates
    buddy_init,             // allocator before anything that allocates
    svfs_init,              // fs before init, which reads the shell from it
    proc_init,
    kthread_init,
    sched_init,             // run queue before kthread_create enqueues
    proc_idleproc_init      // curproc = &idleproc, parent of init
};
const int NUM_INITS = sizeof(init_funcs) / sizeof(init_funcs[0]);

static context_t bootstrap_ctx;

// arguments handed to the shell's main(argc, argv)
static char *shell_argv[] = { "shell", NULL };
static kthread_func_t shell_main;

void *start_initproc(long arg1, void *arg2) {
    proc_initproc = proc_create("init");

    // the shell has to be in memory before its main can become the init
    // thread's function, so load it from disk before creating the thread
    shell_main = proc_shell_start(SHELL_PATH);
    if (shell_main == NULL) {
        fprintf(stderr, "could not load %s from disk (did you run make load-shell?)\n",
                SHELL_PATH);
        context_switch(&bootstrap_ctx, &bios_ctx);
    }

    kthread_t *init_thread = kthread_create(proc_initproc, shell_main, 1, shell_argv);
    assert(init_thread != NULL);

    // don't worry about using the scheduling system...
    curproc = proc_initproc;
    curthr = init_thread;

    context_make_active(&init_thread->kt_ctx);

    return NULL;
}

int main(int argc, char **argv) {
    for (int i = 0; i < NUM_INITS; i++) {
        init_funcs[i]();
    }

    // start_initproc reads the shell off disk, and svfs/disk keep whole 4K
    // blocks on the stack, so one page is not enough: give it a thread-sized stack
    void *bootstrap_stack = page_alloc_n(DEFAULT_STACK_SIZE_PAGES);
    if (bootstrap_stack == NULL) {
        return -1;
    }

    context_setup(&bootstrap_ctx, start_initproc, 0, NULL, bootstrap_stack,
                  DEFAULT_STACK_SIZE_PAGES * PAGE_SIZE, NULL);
    context_switch(&bios_ctx, &bootstrap_ctx);

    // we get back here once the shell's main returns: its thread exits,
    // init has no threads left, proc_cleanup -> initproc_finish -> bios_ctx

    // Test 1: the shell was found on disk and loaded
    assert(shell_main != NULL);
    printf("PASS: shell loaded from %s\n", SHELL_PATH);

    // Test 2: init ran the shell to completion
    assert(proc_initproc != NULL);
    assert(proc_initproc->p_state == PROC_DEAD);
    printf("PASS: init ran the shell and is PROC_DEAD after it exited\n");

    // Test 3: init is still a child of idleproc, and idleproc survived
    assert(proc_initproc->p_pproc == &idleproc);
    assert(idleproc.p_state == PROC_RUNNING);
    printf("PASS: idleproc is init's parent and is still running\n");

    return 0;
}
