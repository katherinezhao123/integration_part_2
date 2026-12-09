#include "proc.h"

proc_t *curproc;

/*
 * TODO: implement me!
 * Hints: we don't have any processes running yet... but what from the process
 * subsystem needs to be initialized?
 */
void proc_init() {
    //initialize list of processors and allocate 
    list_init(&proc_list);
    spinlock_init(&proc_list_lock);
    curproc = NULL; 
    proc_initproc = NULL;
    next_pid=  0; 
    
}
kthread_func_t proc_shell_start(const char *path) {
    vnode_t *vn;


    // read the whole shell binary off the disk into kernel memory
    int npages = (vn->vn_len + PAGE_SIZE - 1) / PAGE_SIZE;
    char *file = page_alloc_n(npages);
    if (file == NULL) return NULL;
    if (vn->vn_ops->read(vn, 0, file, vn->vn_len) != vn->vn_len) {
        page_free_n(file, npages);
        return NULL;
    }

    // main is bytes at a known offset in the file: treat them as a function
    return (kthread_func_t) (file + SHELL_MAIN_OFFSET);
}
/*
 * TODO: implement me!
 * The idle process is a special process that is created by kmain
 * its job is to be the first process on the system, but it does not have any
 * associated threads
 * intialize special idleproc at system startup
 * Hints:
 *   - what would the fields of the process struct be set to for idleproc?
 *   - what is the initial value of curproc? curthr? 
 */
void proc_idleproc_init() {
    //initialize idle proc
    curproc = &idleproc; 
    curproc->p_pid = 0; 
    next_pid ++; 
    strncpy(curproc->p_name, "idle", strlen("idle"));
    
    list_init(&curproc->p_children);
    spinlock_init(&curproc->p_children_lock);
    curproc->p_pproc = NULL;

    list_link_init(&curproc->p_list_link, curproc); //ask re this what is parent 
    spinlock_lock(&proc_list_lock);
    list_insert(&proc_list, &curproc->p_list_link);
    spinlock_unlock(&proc_list_lock);

    list_link_init(&curproc->p_child_link, curproc); 

    curproc->p_status=0; 
    curproc->p_state=PROC_RUNNING; 


}

/*
 * This function is implemented to tell the system to shut down and exit
 */
void initproc_finish() {
    context_switch(&curthr->kt_ctx, &bios_ctx);
}
/*
 * TODO: implement me!
 * Hints:
 *   - make space for the new process using the process allocator
 *   - we need to update the global structures
 *   - the process becomes a child of the current process
 *   - don't forget to synchronize on shared structures!
 */
proc_t *proc_create(const char *name) {
  
    proc_t *new_proc = buddy_obj_alloc(sizeof(proc_t));
    if (new_proc == NULL) return NULL;          
    ZERO(new_proc, sizeof *new_proc);  
    // initialize everything with curproc as parent of new proc 
    new_proc->p_pid = next_pid;
    next_pid++;
    strncpy(new_proc->p_name, name, strlen(name) ); 

    list_init(&new_proc->p_threads);
    spinlock_init(&new_proc->p_threads_lock);

    list_init(&new_proc->p_children);
    spinlock_init(&new_proc->p_children_lock);

    new_proc->p_pproc = curproc; 


    list_link_init(&new_proc->p_list_link, new_proc);
    list_link_init(&new_proc->p_child_link, new_proc); 

    spinlock_lock(&proc_list_lock);
    list_insert(&proc_list, &new_proc->p_list_link);
    spinlock_unlock(&proc_list_lock);

    spinlock_lock(&curproc->p_children_lock);
    list_insert(&curproc->p_children, &new_proc->p_child_link); 
    spinlock_unlock(&curproc->p_children_lock);

    new_proc->p_status = 0;
    new_proc->p_state = PROC_PENDING; 
    //not running yet!

    return new_proc; 
}

/*
 * TODO: implement me!
 * Hints: anything that was allocated needs to be deallocated... deallocated
 * objects should not be accessible by anyone else!
 */
void proc_destroy(proc_t *proc) {
    //remove from list of procs and deallocate
    spinlock_lock(&proc_list_lock);
    list_remove_link(&proc_list, &proc->p_list_link);
    spinlock_unlock(&proc_list_lock);
    buddy_obj_free(sizeof(proc_t), proc);
}

/*
 * TODO: implement me!
 * Hints: anything that was allocated needs to be deallocated... deallocated
 * objects should not be accessible by anyone else!
 */
void proc_cleanup() {
    //kill proc, remove all children of curproc and link them as children of idleproc 
    curproc->p_state = PROC_DEAD;

    spinlock_lock(&curproc->p_children_lock);
    while (curproc->p_children.size != 0 ){
        list_link_t *link = list_remove_front(&curproc->p_children);
        proc_t *child = link->parent;
        if (child->p_state == PROC_DEAD) {
            continue;  
        }
        child->p_pproc = &idleproc;
        spinlock_lock(&idleproc.p_children_lock);
        list_insert(&idleproc.p_children, link);
        spinlock_unlock(&idleproc.p_children_lock);
    }
    spinlock_unlock(&curproc->p_children_lock);
    
    //if init proc call init finish 
    if (curproc == proc_initproc){
        initproc_finish();
    }

}

/*
 * TODO: implement me!
 * Hints: how should a process behave if all threads exit?
 */
 //what does retval used tor what happens based on each case 
void proc_thread_exiting(void *retval) {
    //remove thread, if its last thread we cleanup proc
    spinlock_lock(&curproc->p_threads_lock); 
    list_remove_link(&curproc->p_threads, &curthr->kt_plink);
    long remaining = curproc->p_threads.size;
    spinlock_unlock(&curproc->p_threads_lock);

    if (remaining == 0) {
        proc_cleanup();
    }

}

/*
 * TODO: implement me!
 * Hints:
 *   - cancel all threads associated with the provided process
 *   - protect access to the threads list
 */
void proc_kill(proc_t *proc, long status) {
    //remove all threads of the proc and cancel 
    proc->p_status = status;
    spinlock_lock(&proc->p_threads_lock);
    list_link_t *link;
    while ((link = list_remove_front(&proc->p_threads))!=NULL){
        kthread_t *thr = (kthread_t *) link->parent;
        kthread_cancel(thr, NULL);
        
    }
    spinlock_unlock(&proc->p_threads_lock);
}   

/*
 * TODO: implement me!
 * Hints:
 *  - protect access to the process list
 *  - kill the current process at the very end... don't kill before function
 * finishes!
 */
void proc_kill_all() {
    //iterate through all procs not curproc and kill

    spinlock_lock(&proc_list_lock);
    list_link_t *link; 
    for(link = proc_list.head; link != NULL; link = link->next){
        proc_t *p = (proc_t *) link->parent;
        if (p!=curproc){
            proc_kill(p, 0);
        }
    }
    spinlock_unlock(&proc_list_lock);
}

