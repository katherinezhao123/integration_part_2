#include "kthread.h"
#include "proc.h"
#include "sched.h"
#include "svfs.h"
#include "buddy_allocator.h"
#include <assert.h>
#include <stdio.h>

// init's job is now to run the shell from disk (make run puts it there)

typedef void (*init_func_t)();
init_func_t init_funcs[] = {
    (init_func_t) mem_init,
    buddy_init,
    svfs_init, // init reads the shell from the file system
    proc_init,
    kthread_init,
    sched_init,
    proc_idleproc_init
};

static context_t bootstrap_ctx;
static char *shell_argv[] = { "shell", NULL };

void *start_initproc(long arg1, void *arg2) {
    proc_initproc = proc_create("init");

    // the shell must be in memory before its main can be init's thread function
    kthread_func_t shell_main = proc_shell_start(SHELL_PATH);
    assert(shell_main != NULL);

    kthread_t *init_thread = kthread_create(proc_initproc, shell_main, 1, shell_argv);
    curproc = proc_initproc;
    curthr = init_thread;
    context_make_active(&init_thread->kt_ctx);
    return NULL;
}

int main(int argc, char **argv) {
    for (int i = 0; i < sizeof(init_funcs) / sizeof(init_funcs[0]); i++) {
        init_funcs[i]();
    }

    // reading from disk uses more than one page of stack
    void *bootstrap_stack = page_alloc_n(DEFAULT_STACK_SIZE_PAGES);
    context_setup(&bootstrap_ctx, start_initproc, 0, NULL, bootstrap_stack,
                  DEFAULT_STACK_SIZE_PAGES * PAGE_SIZE, NULL);
    context_switch(&bios_ctx, &bootstrap_ctx);

    // back here once the shell's main returns
    assert(proc_initproc->p_state == PROC_DEAD);
    printf("PASS: init ran the shell from disk and exited\n");
    return 0;
}
