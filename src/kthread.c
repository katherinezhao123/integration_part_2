#include "kthread.h"
#include "buddy_allocator.h"

kthread_t *curthr;

/*
 * TODO: implement me!
 * Hints: we don't have any threads running yet... but what from the thread
 * subsystem needs ot be initialized?
 */
void kthread_init() {
//structure, register, stck size  check the header file 
// are we simply initalizing the thread subsystem attribute? if so, why do we need the stack size, structure register 
    // slab_allocator_init(&kthread_allocator, sizeof(*curthr)); // all you need here?
}


/*
 * TODO: implement me!
 * Hints:
 *   - make space for the new thread using the kthread allocator
 *   - set default values for thread fields
 *   - you will need to allocate a kernel stack
 *   - you will need to set up the thread's context
 *     --> for now, the page table for the process is NULL
 *   - remember to add the thread to the proc's p_thread list
 *   - initialize the kt_recent_core to ~0UL (unsigned -1)
 *   - return NULL if allocation not possible
 */
kthread_t *kthread_create(proc_t *proc, kthread_func_t func, long arg1,
                          void *arg2) {
    // not current thread
    kthread_t *new_thread = buddy_obj_alloc(sizeof(kthread_t));
    if (new_thread == NULL) return NULL;
    ZERO(new_thread, sizeof *new_thread);  
   
    new_thread->kt_kstack =page_alloc_n(DEFAULT_STACK_SIZE_PAGES); 
    if (new_thread->kt_kstack == NULL) {        
        buddy_obj_free(sizeof(kthread_t), new_thread);
    return NULL;
}
    new_thread->kt_retval = 0; //some default value rn
    new_thread->kt_recent_core = ~0UL;
    new_thread->kt_errno = 0; 

    //context__setup, we dont know the size of the stack
    context_setup(&new_thread->kt_ctx, func, arg1, arg2, new_thread->kt_kstack, DEFAULT_STACK_SIZE_PAGES *PAGE_SIZE,NULL );
    new_thread->kt_proc = proc; 
    new_thread->kt_cancelled = 0;
    new_thread->kt_state = KT_RUNNABLE; 

    spinlock_init(&new_thread->kt_lock);

    list_link_init(&new_thread->kt_plink, new_thread); 
    spinlock_lock(&proc->p_threads_lock);
    list_insert(&proc->p_threads, &new_thread->kt_plink);
    spinlock_unlock(&proc->p_threads_lock);


    list_link_init(&new_thread->kt_qlink, new_thread); //second input
    spinlock_lock(&kt_runq.tq_lock);
    list_insert(&kt_runq.tq_list, &new_thread->kt_qlink);
    spinlock_unlock(&kt_runq.tq_lock);
    
    return new_thread; // not this
}

/*
 * TODO: implement me!
 * Hints:
 *   - the only parts of the context that must be initialized are c_kstack and
 *     c_kstacksz
 *   - the thread's process should be set outside of this function
 *   - copy over the retval, errno, and cancelled... other fields should be
 *     freshly initialized
 *   - remember to protect access to the thread via its spinlock
 *   - see kthread_create for more hints!
 */
kthread_t *kthread_clone(kthread_t *thread) {
    // setting the clone to curthr? or a separate thread we return and not curthr -- separate thread
    kthread_t *new_thread = buddy_obj_alloc(sizeof(kthread_t));
    if (new_thread == NULL) return NULL;
    ZERO(new_thread, sizeof *new_thread);    
    
    //new thread will have attributes of thread, like create
    new_thread->kt_kstack =page_alloc_n(DEFAULT_STACK_SIZE_PAGES); // default page number instead of 1
    // new_thread->kt_kstacksz = DEFAULT_STACK_SIZE_PAGES *PAGE_SIZE; where is this
    if (new_thread->kt_kstack == NULL) {       
        buddy_obj_free(sizeof(kthread_t), new_thread);
    return NULL;
    }
    new_thread->kt_retval = thread->kt_retval;
    new_thread->kt_recent_core = ~0UL;
    new_thread->kt_errno = thread->kt_errno; // additional field integer value; right now 0

    new_thread->kt_ctx = thread->kt_ctx; //should it be the same thing

    
    new_thread->kt_cancelled = thread->kt_cancelled;
    new_thread->kt_state = KT_RUNNABLE; //is this on the queue and runnable? or is it currently running
    spinlock_init(&new_thread->kt_lock);
    list_link_init(&new_thread->kt_plink, new_thread); //second input
    spinlock_lock(&new_thread->kt_proc->p_threads_lock);
    list_insert(&new_thread->kt_proc->p_threads, &new_thread->kt_plink);
    spinlock_unlock(&new_thread->kt_proc->p_threads_lock);

    list_link_init(&new_thread->kt_qlink, new_thread); //second input

    spinlock_lock(&kt_runq.tq_lock);
    list_insert(&kt_runq.tq_list, &new_thread->kt_qlink);
    spinlock_unlock(&kt_runq.tq_lock);

    return new_thread;

}

/*
 * TODO: implement me!
 * Hints:
 *   - deallocate thread memory
 *   - remove thread from process' thread list
 *   - protect all accesses to shared data
 *   - don't forget to free thread's stack!
 */
void kthread_destroy(kthread_t *thread) {
    //remove thread from processors, and free the stack before deallocating
    spinlock_lock(&thread->kt_proc->p_threads_lock);
    list_remove_link(&thread->kt_proc->p_threads, &thread->kt_plink);
    page_free_n(&thread->kt_kstack, DEFAULT_STACK_SIZE_PAGES);
    spinlock_unlock(&thread->kt_proc->p_threads_lock);
    buddy_obj_free(sizeof(kthread_t), thread);

}

/*
 * TODO: implement me!
 * Hints:
 *   - cannot "cancel" the current thread, so call exit
 *   - mark the thread as cancelled and stop executing
 *   - remember to the protect access to the thread
 */
void kthread_cancel(kthread_t *thread, void *retval) {
    if (thread == curthr){
        kthread_exit(retval);
        return;
    }
    // cancel thread while locking the list of threads 
    spinlock_lock(&thread->kt_lock);
    thread->kt_cancelled = 1; 
    thread->kt_retval = retval;
    thread->kt_state = KT_EXITED;//what is the state does it cancel  -- dead
    spinlock_unlock(&thread->kt_lock);
    //what does it mean to protect access -- not to worry

}

/*
 * TODO: implement me!
 * Hints: there's (some but) not much to do here... remember, it's up to the
 * parent process to manage its threads!
 */
void kthread_exit(void *retval) {
    //exit through process and switch like init
    curthr->kt_state = KT_EXITED;
    curthr->kt_retval = retval;
    proc_thread_exiting(retval);
    sched_switch();


}
