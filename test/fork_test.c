#include "kthread.h"
#include "proc.h"
#include "sched.h"
#include "buddy_allocator.h"
//idk if we can include these for tests...
#include <assert.h>
#include <stdio.h>

const int NUM_INITS = 6;

typedef void (*init_func_t)();
init_func_t init_funcs[] = { // all inits happen when this is called dont need to add them separately
    mem_init,
    buddy_init,
    proc_init,
    kthread_init,
    sched_init,
    proc_idleproc_init
};

proc_t *child_proc; // putting this outside of functions so that we can test for it in main

static context_t bootstrap_ctx;

static void *childproc_run(long arg1, void *arg2) {
    return NULL;
}

static void *initproc_run(long arg1, void *arg2) {
    // proc_t *init = start_initproc(arg1, arg2); do we do this or is it done already in main somehow
    // create a new process taht executes childproc run function
    //create child process:
    child_proc = proc_create("child"); // maybe 'c' if a string doesnt work idk

    // create thread on process?
    kthread_t *child_thread = kthread_create(child_proc, childproc_run, arg1, arg2); // ???

    while (child_proc->p_state != PROC_DEAD) {
        // do smth? wait??
        sched_switch();
    }
    
    return NULL; // not sure what to return here
}

void *start_initproc(long arg1, void *arg2) {
    proc_initproc = proc_create("init");
    kthread_t *init_thread = kthread_create(proc_initproc, initproc_run, 0, NULL);

    // don't worry about using the scheduling system...
    curproc = proc_initproc;
    curthr = init_thread;

    context_make_active(&init_thread->kt_ctx);

    return NULL;
}

int main(int argc, char **argv) {
    // initialize subsystems
    for (int i = 0; i < NUM_INITS; i++) {
        init_funcs[i]();
    }

    void *bootstrap_stack = page_alloc_n(1);
    if (bootstrap_stack == NULL) {
        return -1;
    }

    context_setup(&bootstrap_ctx, start_initproc, 0, NULL, bootstrap_stack, PAGE_SIZE, NULL);
    context_switch(&bios_ctx, &bootstrap_ctx); // saves this as the place where bios ctx will restore

    // TODO: what do you expect when you get heb 59re? Add test cases here!

    // Test 1: the child process was actually created 
    assert(child_proc != NULL);
    printf("PASS: child_proc was created\n");

    // Test 2: the child's parent is initproc specifically, not idleproc
    assert(child_proc->p_pproc == proc_initproc);
    printf("PASS: child_proc's parent is proc_initproc\n");

    // Test 3: idleproc never dies, no matter what its children do
    assert(idleproc.p_state == PROC_RUNNING);
    printf("PASS: idleproc is still running\n");

    // Test 4: the child ran to completion and was marked dead 
    assert(child_proc->p_state == PROC_DEAD);
    printf("PASS: child_proc reached PROC_DEAD\n");

    // Test 5: child and initproc have distinct PIDs, and the child's pid is greater than init_procs 
    assert(child_proc->p_pid != proc_initproc->p_pid);
    assert(child_proc->p_pid > proc_initproc->p_pid);
    printf("PASS: child_proc has a later, distinct pid from initproc\n");


    // Test 6: child_proc's thread list should be empty
    assert(child_proc->p_threads.size == 0);
    printf("PASS: child_proc's thread list is empty after its thread exited\n");

    return 0;
}
