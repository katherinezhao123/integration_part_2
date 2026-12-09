#include "proc_shell.h"

#include "buddy_allocator.h"
#include "elf_loader.h"
#include "vfs.h"
#include "vnode.h"

/*
 * Address of the shell's main function. The binary is linked with
 * -fno-pie -no-pie at a fixed base, so this never moves. Find it with
 *
 *     objdump -d bin/shell | grep '<main>:'
 *
 * `make shell` writes it into shell_addr.h for you, so the value can't go
 * stale when the shell is recompiled.
 */
#include "shell_addr.h"

kthread_func_t proc_shell_start(const char *path) {
    vnode_t *vn;

    // 1. find the shell through the file system, the same way namev_open
    //    finds any other file
    if (namev_open(vfs_root_fs.fs_root, path, &vn) < 0) {
        return NULL;
    }
    if (vn->vn_mode != REGULAR || vn->vn_len <= 0) {
        return NULL;
    }

    // 2. read the whole file into kernel memory
    long len = vn->vn_len;
    int npages = (int) ((len + PAGE_SIZE - 1) / PAGE_SIZE);
    char *image = page_alloc_n(npages);
    if (image == NULL) {
        return NULL;
    }

    long got = 0;
    while (got < len) {
        long n = vn->vn_ops->read(vn, got, image + got, len - got);
        if (n <= 0) {
            break;
        }
        got += n;
    }
    if (got != len) {
        page_free_n(image, npages);
        return NULL;
    }

    // 3. put the segments where the shell expects them and hook up its libc
    //    calls; after this the bytes we read are copied into place, so the
    //    file buffer can go back to the buddy allocator
    long loaded = elf_load_image(image, len);
    page_free_n(image, npages);
    if (loaded < 0) {
        return NULL;
    }

    // 4. the hard-coded address must land in the shell's code
    if (!elf_addr_is_code(SHELL_MAIN_ADDR)) {
        elf_unload_image();
        return NULL;
    }

    // a function name is just an address with a body behind it: point a
    // thread-function pointer at the shell's main
    kthread_func_t shell_main = (kthread_func_t) SHELL_MAIN_ADDR;
    return shell_main;
}
