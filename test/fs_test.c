#include <stdio.h>
#include <assert.h>
#include "vfs.h"
#include "vnode.h"
#include "svfs.h"
#include "dirent.h"
#include "slab_allocator.h"
#include "buddy_allocator.h"
#include "sys/mem/mem.h"
#include "util/string.h"

#include "sys/disk/disk.h"
//RUN THIS WITH make run

// launch svfs and read file from host to fs 
static int do_put(const char *host, const char *path) {
    FILE *f = fopen(host, "rb");
    if (!f) { printf("cannot open %s\n", host); return 1; }

    vnode_t *root = vfs_root_fs.fs_root, *v;
    const char *name = path + 1;          
    assert(root->vn_ops->mknod(root, name, strlen(name), &v) == 0);

    char buf[4096]; long pos = 0, n;
    while ((n = fread(buf, 1, sizeof buf, f)) > 0) {
        assert(v->vn_ops->write(v, pos, buf, n) == n);
        pos += n;
    }
    fclose(f);
    printf("PASS: put %s -> %s (%ld bytes)\n", host, path, pos);
    return 0;
}

//launch svfs and read from fs to host 
static int do_get(const char *path, const char *host) {         
    vnode_t *v;
    assert(namev_open(vfs_root_fs.fs_root, path, &v) == 0);
    FILE *f = fopen(host, "wb");
    assert(f != NULL);
    char buf[4096]; long pos = 0, n;
    while ((n = v->vn_ops->read(v, pos, buf, sizeof buf)) > 0) {
        fwrite(buf, 1, n, f);
        pos += n;
    }
    fclose(f);
    printf("PASS: get %s -> %s (%ld bytes)\n", path, host, pos);
    return 0;
}

//create file in fs and flushed to disk
static int do_write(const char *path, const char *text) {
    vnode_t *root = vfs_root_fs.fs_root, *v;
    const char *name = path + 1;                 
    long n = strlen(text);

    assert(root->vn_ops->mknod(root, name, strlen(name), &v) == 0);
    assert(v->vn_ops->write(v, 0, text, n) == n);
    printf("PASS: wrote %ld bytes to %s\n", n, path);
    return n;
}

//disk memory readable on next run 
static int do_cat(const char *path) {                      
    vnode_t *v;
    char buf[4096]; long n;
    assert(namev_open(vfs_root_fs.fs_root, path, &v) == 0);
    n = v->vn_ops->read(v, 0, buf, sizeof buf - 1);
    assert(n >= 0);
    buf[n] = 0;
    printf("PASS: read back %s: \"%s\"\n", path, buf);
    return 0;
}
//make fs with nested folders, and count how many files are nested. lookup the innermost file and read into it 
static int do_self(void) {
    vnode_t *root = vfs_root_fs.fs_root, *d, *f, *p;
    assert(root->vn_mode == DIRECTORY);
    assert(namev_open(root, "/.", &p) == 0 && p == root);

    assert(root->vn_ops->mkdir(root, "dir", 3, &d) == 0);
    assert(d->vn_ops->mknod(d, "file", 4, &f) == 0);
    assert(d->vn_ops->mknod(d, "file", 4, &p) < 0); 

    assert(namev_open(root, "/dir/file", &p) == 0 && p == f);
    assert(namev_get_parent(d, &p) == 0 && p == root);
    assert(namev_open(root, "/dir/nope", &p) < 0);

    dirent_t *e; int count = 0;                   
    for (long pos = 0; d->vn_ops->readdir(d, pos, &e) == 0; pos += sizeof(dirent_t))
        count++;
    assert(count == 3);
    printf("PASS: mkdir, nested file, lookup, parent, readdir\n");
    return 0;
}

//init func
static void mem_init_w() { mem_init(); }

int main(int argc, char **argv) {
    mem_init_w();
    buddy_init();
    svfs_init();

    do_put("bin/in.bin", "/in.bin");
    do_get("/in.bin", "bin/out.bin");
    do_write("/test.txt", "hello");
    do_put("bin/shell", "/shell");   // the shell binary, for init to run later

    svfs_init();           

    do_cat("/test.txt");
    do_self();
    return 0;
}