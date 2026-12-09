#include "vfs.h"
#include "vnode.h"
#include "dirent.h"

/*
 * TODO: implement me!
 */
long namev_lookup(vnode_t *dir, const char *name, long namelen,
                  vnode_t **out) {
    //if any invalid inputs else use the vn ops
    if (!dir || !name || !out || namelen <= 0) {
        return -1;
    }
    if (dir->vn_mode != DIRECTORY || dir->vn_ops->lookup == NULL) {
        return -1;
    }
    return dir->vn_ops->lookup(dir, name, namelen, out);
}

/*
 * TODO: implement me!
 */
long namev_open(vnode_t *base, const char *path, vnode_t **res_vnode) {
    //check for invalid inputs 
    if (!base || !path || !res_vnode) {
        return -1;
    }
    //load the current vnode for path we are on 
    vnode_t *cur = (*path == '/') ? base->vn_fs->fs_root : base;
    const char *p = path;
    //look for the end of the path to set to the node
    while (*p) {
        while (*p == '/') {
            p++;
        }
        if (!*p) {
            break;
        }
        const char *start = p;
        while (*p && *p != '/') {
            p++;
        }
        long len = p - start;
        if (len > NAME_LEN) {
            return -1; 
        }

        vnode_t *next;
        if (namev_lookup(cur, start, len, &next) < 0) {
            return -1;
        }
        cur = next;
    }
    *res_vnode = cur;
    return 0;
}

/*
 * TODO: implement me!
 */
long namev_get_child(vnode_t *base, const char *name, long namelen,
                     vnode_t **out) {
    //check invalid input
    if (namelen > NAME_LEN) {
        return -1;
    }
    return namev_lookup(base, name, namelen, out);
}

/*
 * TODO: implement me!
 */
long namev_get_parent(vnode_t *base, vnode_t **out) {
    return namev_lookup(base, "..", 2, out);
}

/*
 * TODO: implement me!
 */
long namev_is_descendent(vnode_t *a, vnode_t *b) {
    //check invalid inputs
    if (!a || !b) return -1;

    vnode_t *cur = a;
    vnode_t *par = NULL;

    //iterate until you get to the parent
    while (cur != b) {                       
        if (namev_get_parent(cur, &par) < 0) {
            return -1;
        }
        if (par == cur) {
            return 0;
        }         
        cur = par;
    }
    return 1;
}
