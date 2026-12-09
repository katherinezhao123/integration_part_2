#include "kthread.h"
#include "proc.h"
#include "sched.h"
#include <assert.h> // idk if i can add this
#include <stdio.h> // idk if i can add this

const int NUM_INITS = 6;

typedef void (*init_func_t)();
init_func_t init_funcs[] = {
    mem_init,
    slab_init,
    proc_init,
    kthread_init,
    sched_init,
    proc_idleproc_init
};

static context_t bootstrap_ctx;

static void *initproc_run(long arg1, void *arg2) {
    return NULL;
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

    kthread_t *init_thread = kthread_create(proc_initproc, initproc_run, 0, NULL);
    assert(init_thread !=NULL);
    
    // TODO: what do you expect when you get here? Add test cases here!


    // Test 1: initproc runs to completion and is marked dead
    assert(proc_initproc != NULL);
    assert(proc_initproc->p_state == PROC_DEAD);
    printf("PASS: proc_initproc is PROC_DEAD after finishing\n");

    // Test 2: idleproc is the parent of initproc 
    assert(proc_initproc->p_pproc == &idleproc);
    assert(idleproc.p_state == PROC_RUNNING);
    printf("PASS: idleproc is initproc's parent and is still running\n");

    // Test 3: proc_initproc should have a distinct, nonzero pid from idleproc
    assert(proc_initproc->p_pid != idleproc.p_pid);
    printf("PASS: proc_initproc has a distinct pid from idleproc\n");

    // Test 4: idleproc's children list should contain proc_initproc's link
    assert(idleproc.p_children.size >= 1);
    printf("PASS: idleproc.p_children is non-empty after initproc was created\n");

    //Test 5: after proc_cleanup, initproc's p_children should be empty
    assert(proc_initproc->p_children.size == 0);
    printf("PASS: proc_initproc has no children\n");

    return 0;
}
