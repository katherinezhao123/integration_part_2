#include <stdio.h> // (no <stdlib.h>: its pid_t clashes with util/ktypes.h)

#include "vfs.h"
#include "vnode.h"
#include "svfs.h"
#include "buddy_allocator.h"
#include "elf_loader.h"
#include "shell_addr.h"
#include "sys/mem/mem.h"
#include "util/string.h"

/*
 * Copy a binary from the host onto our svfs disk and make it reachable by
 * path through the file system interface.
 *
 *     ./bin/install_shell bin/shell /shell
 *
 * The path must be a single name in the root directory.
 */

// the whole disk is 161 blocks, so no file can be bigger than this
#define MAX_BIN_SIZE (161 * SV_BLOCK_SIZE)
static char bin[MAX_BIN_SIZE];
static char back[MAX_BIN_SIZE];

static long read_host_file(const char *host, char *buf) {
    FILE *f = fopen(host, "rb");
    if (!f) {
        return -1;
    }
    long len = (long) fread(buf, 1, MAX_BIN_SIZE, f);
    if (!feof(f)) {
        len = -1; // bigger than the disk
    }
    fclose(f);
    return len;
}

int main(int argc, char **argv) {
    if (argc != 3 || argv[2][0] != '/') {
        fprintf(stderr, "usage: %s <host binary> </name on disk>\n", argv[0]);
        return 1;
    }
    const char *host = argv[1];
    const char *path = argv[2];
    const char *name = path + 1;

    long len = read_host_file(host, bin);
    if (len <= 0) {
        fprintf(stderr, "cannot read %s\n", host);
        return 1;
    }

    // same bring-up order as every other test: memory, allocator, fs
    mem_init();
    buddy_init();
    svfs_init();

    vnode_t *root = vfs_root_fs.fs_root;
    vnode_t *v;

    // 1. a directory entry for the binary in the root directory. if it is
    //    already there (installed on an earlier run) write over it
    if (root->vn_ops->lookup(root, name, strlen(name), &v) < 0 &&
        root->vn_ops->mknod(root, name, strlen(name), &v) < 0) {
        fprintf(stderr, "could not create %s in the root directory\n", path);
        return 1;
    }

    // 2. write the binary one block at a time
    for (long pos = 0; pos < len; pos += SV_BLOCK_SIZE) {
        long n = len - pos < SV_BLOCK_SIZE ? len - pos : SV_BLOCK_SIZE;
        if (v->vn_ops->write(v, pos, bin + pos, n) != n) {
            fprintf(stderr, "write failed at byte %ld (disk full?)\n", pos);
            return 1;
        }
    }

    // 3. prove it is reachable by path and byte-identical
    vnode_t *check;
    if (namev_open(root, path, &check) < 0 || check->vn_len != len) {
        fprintf(stderr, "%s is not reachable through the file system\n", path);
        return 1;
    }
    long got = 0, n;
    while (got < len && (n = check->vn_ops->read(check, got, back + got, len - got)) > 0) {
        got += n;
    }
    for (long i = 0; i < len; i++) {
        if (got != len || back[i] != bin[i]) {
            fprintf(stderr, "%s on disk does not match %s (byte %ld)\n", path, host, i);
            return 1;
        }
    }

    // 4. notes for the process subsystem: where the file lives and where main is
    svfs_node_t *node = (svfs_node_t *) check;
    unsigned long main_addr = SHELL_MAIN_ADDR;
    long main_off = elf_vaddr_to_file_offset(bin, len, main_addr);

    printf("PASS: installed %s -> %s (%ld bytes)\n", host, path, len);
    printf("  inode:      %ld\n", node->inode.svi_number);
    printf("  data blocks:");
    for (int i = 0; i < SV_NDIRECT_BLKS && node->inode.svi_direct_blocks[i]; i++) {
        printf(" %ld", node->inode.svi_direct_blocks[i]);
    }
    printf("%s\n", node->inode.svi_indirect_block ? " (+ indirect)" : "");
    printf("  main:       0x%lx (byte %ld of the file, block %ld offset %ld)\n",
           main_addr, main_off, main_off / SV_BLOCK_SIZE, main_off % SV_BLOCK_SIZE);

    return 0;
}
