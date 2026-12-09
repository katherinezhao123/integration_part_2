#ifndef __PROC_SHELL_H__
#define __PROC_SHELL_H__

#include "util/ktypes.h" // kthread_func_t

// where the shell lives in our file system (written there by install_shell)
#define SHELL_PATH "/shell"

/*
 * Load the shell binary from the file system and return a pointer to its main
 * function, typed the same way as every other thread function so it can be
 * handed straight to kthread_create.
 *
 * This has to run before the init thread is created: kthread_create needs the
 * function pointer, and the pointer is only meaningful once the shell's bytes
 * are in memory at the addresses it was linked for.
 *
 * Requires mem_init, buddy_init and svfs_init to have run.
 *
 * @param path: absolute path of the shell binary in our file system
 * @returns: the shell's main as a kthread_func_t, or NULL on failure
 */
kthread_func_t proc_shell_start(const char *path);

#endif // __PROC_SHELL_H__
