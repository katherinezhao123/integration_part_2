#include "svfs.h"

#include "dirent.h"
#include "pframe.h"
#include "mobj.h"
#include "sys/disk/disk.h"
#include "buddy_allocator.h"
#include "util/string.h"
#include <stdio.h>’
#define ZERO(p, n) do {                              \
    char *_z = (char *)(p);                          \
    for (long _i = 0; _i < (long)(n); _i++) _z[_i] = 0; \
} while (0)

fs_ops_t svfs_fsops = { .fs_init = svfs_init,
                        .read_vnode = svfs_read_vnode};

static vnode_ops_t svfs_dir_vops = {.read = NULL,
                                    .write = NULL,
                                    .mknod = svfs_mknod,
                                    .mkdir = svfs_mkdir,
                                    .lookup = svfs_lookup,
                                    .readdir = svfs_readdir,
                                    .read_pframe = svfs_read_pframe,
                                    .write_pframe = svfs_write_pframe,
                                    .flush_pframe = NULL};

static vnode_ops_t svfs_file_vops = {.read = svfs_read,
                                     .write = svfs_write,
                                     .mknod = NULL,
                                     .mkdir = NULL,
                                     .lookup = NULL,
                                     .readdir = NULL,
                                     .read_pframe = svfs_read_pframe,
                                     .write_pframe = svfs_write_pframe,
                                     .flush_pframe = NULL};

static svfs_t svfs_instance;

static mobj_ops_t svfs_mobj_ops = { vnode_read_pframe, vnode_write_pframe,
                                    vnode_flush_pframe };

/*
 * TODO: implement me!
 *
 * Hints:
 *   - what is the main file system reference? how should our svfs instance
 *     refer to this main system?
 *   - it is your job here to implement both the fields of the svfs_t struct
 *     and the fs_t struct!
 */

void svfs_init() {
    //allocate fs for scfs 
    fs_t *fs = &vfs_root_fs;
    svfs_instance.svfs_fs = fs;
    spinlock_init(&svfs_instance.svfs_mutex);

    //initalize allocation for node and pframe, point frame vnode allocator 
    svfs_node_t *root = buddy_obj_alloc(sizeof(svfs_node_t));
    
    fs->fs_ops = &svfs_fsops;
    list_init(&fs->vnode_list);
    spinlock_init(&fs->vnode_list_mutex);

    //read from disk the super block and write to it 
    char buf[SV_BLOCK_SIZE];
    read_disk_block(SV_SUPER_BLOCK, buf);
    memcpy(&svfs_instance.svfs_super, buf, sizeof(svfs_super_t));
    //set the root to instance provided 

    ZERO(root, sizeof *root);
    root->inode.svi_number = svfs_instance.svfs_super.svs_root_inode;
    svfs_read_vnode(fs, &root->vnode);
    list_insert(&fs->vnode_list, &root->vnode.vn_link);
    fs->fs_root = &root->vnode;

}

/*
 * Initialize a svfs_node/vnode after reading a file from disk.
 *
 * TODO: implement me!
 *
 * Hints:
 *   - how do we get data from disk?
 *   - what should the svfs_node/vnode fields be for a given file?
 *   - think about the distinction between normal file and directory!
 */
void svfs_read_vnode(fs_t *fs, vnode_t *vn) {
    // initialize inode from provided vnode
    svfs_node_t *node = (svfs_node_t *)vn;
    svfs_inode_t *in = &node->inode;
    long ino = in->svi_number;

    //read the disk data and copy to inode 
    char buf[SV_BLOCK_SIZE];
    read_disk_block(1 + ino, buf);      
    memcpy(in, buf, sizeof *in);
    in->svi_number = ino;        
    node->dirtied_inode = 0;
    
    //fs allocation 
    vn->vn_fs  = fs;
    vn->vn_len = in->svi_un.svi_size;

    // . or .. 
    int isdir = (ino == svfs_instance.svfs_super.svs_root_inode);
    if (!isdir && vn->vn_len >= (long)(2 * sizeof(dirent_t)) &&
        in->svi_direct_blocks[0] != 0) {
        read_disk_block(in->svi_direct_blocks[0], buf);
        dirent_t *e = (dirent_t *)buf;
        isdir = e[0].d_ino == ino && strcmp(e[0].d_name, ".") == 0 &&
                strcmp(e[1].d_name, "..") == 0;
    }

    //check if in dir or not
    if (isdir) {
        vn->vn_mode = DIRECTORY;
    } else {
        vn->vn_mode = REGULAR;
    }
    if (isdir) {
        vn->vn_ops = &svfs_dir_vops;
    } else{
        vn->vn_ops = &svfs_file_vops;
    }

    //create mobj for the next vn to correspond to and insert to list 
    mobj_create(&vn->vn_mobj, &svfs_mobj_ops);
    vn->vn_mobj.parent = vn;
    list_link_init(&vn->vn_link, vn);
}


/*
 * Check the super block. Return 0 on success, else -1
 *
 * TODO: implement me!
 */
long svfs_check_super(svfs_super_t *super) {
    //super block if magic, has inodes and has free nodes
    if (super->svs_magic != SV_MAGIC_NO) return -1;
    if (super->svs_num_inodes <= 0) return -1;
    if (super->svs_root_inode < 0 || super->svs_root_inode >= super->svs_num_inodes) return -1;
    if (super->svs_nfree < 1 || super->svs_nfree > SV_NFBLKS_PER_NODE) return -1;
    return 0;
}

/*
 * On file creation, this is called to attach an inode to the newly created
 * file. Choose an unused inode from the file system. Returns 0 on succes,
 * -1 on failure.
 *
 * TODO: implement me!
 *
 * Hints:
 *   - what is the next available inode?
 *   - where do we find the next available inode after we allocate this inode?
 */
long svfs_alloc_inode(svfs_t *svfs) {
    spinlock_lock(&svfs->svfs_mutex);
    long ino = svfs->svfs_super.svs_free_inode;
    if (ino == 0) {                     
        spinlock_unlock(&svfs->svfs_mutex); //check the allcation possibility
        return -1;
    }

    char ibuf[SV_BLOCK_SIZE], sbuf[SV_BLOCK_SIZE];
    read_disk_block(1 + ino, ibuf);
    svfs_inode_t *in = (svfs_inode_t *)ibuf;
    svfs->svfs_super.svs_free_inode = in->svi_un.svi_next_free;
    ZERO(ibuf, sizeof ibuf);
    in->svi_number = ino;
    in->svi_count = 1;
    write_disk_block(1 + ino, ibuf);
    ZERO(sbuf, sizeof sbuf);
    memcpy(sbuf, &svfs->svfs_super, sizeof(svfs_super_t));
    write_disk_block(SV_SUPER_BLOCK, sbuf);
    read_disk_block(1 + ino, sbuf);
    fflush(stdout);
    spinlock_unlock(&svfs->svfs_mutex);
    return ino;
}

/*
 * Find a directory entry from a svfs_node with the input name/namelen and
 * pass the associated svfs_node/vnode to the ent pointer. Return 0 on success,
 * else -1.
 *
 * TODO: implement me!
 *
 * Hints:
 *   - how should we read a directory entry?
 */
long svfs_find_dirent(svfs_node_t *dir, const char *name, long namelen,
                      svfs_node_t *ent) {
    //if this does not exist in the page table 
    if (namelen <= 0 || namelen > NAME_LEN) return -1;
    dirent_t e;
    //iterate through until we hit right node
    for (long pos = 0; pos < dir->vnode.vn_len; pos += sizeof(dirent_t)) {
        if (mobj_read(&dir->vnode.vn_mobj, pos, sizeof e, (char *)&e)
            != (long)sizeof e) return -1;
        if (strncmp(e.d_name, name, namelen) == 0 && e.d_name[namelen] == '\0') {
            if (ent) ent->inode.svi_number = e.d_ino;  
            return 0;
        }
    }
    return -1;
}

/*
 * Read len bytes from the file associated with the vnode_t from position pos
 * and save the result into the buffer. Return 0 on success, -1 on failure.
 *
 * TODO: implement me!
 *
 * Hints:
 *   - where is the data?
 *   - how do we access data from a svfs_node/vnode?
 */
long svfs_read(vnode_t *vnode, long pos, void *buf, long len) {
    //is valid input
    if (pos < 0 || len < 0) return -1;
    //if the position is not valid 
    // Should change to -1
    if (pos >= vnode->vn_len) return 0;
    if (len > vnode->vn_len - pos) len = vnode->vn_len - pos;
    return mobj_read(&vnode->vn_mobj, pos, len, buf);
}

/*
 * Write len bytes from the buffer into the file at position pos. If the write
 * requires more bytes than are currently available, svfs should allocate
 * another data block to the file. Returns 0 on success, else -1.
 *
 * TODO: implement me!
 *
 * Hints:
 *   - where do new data blocks come from?
 *   - where should we put the data relative to the vnode?
 */
long svfs_write(vnode_t *vn, long pos, const void *buf, long len) {
    svfs_node_t *node = (svfs_node_t *)vn;
    //is valid input 
    if (pos < 0 || len < 0) return -1;
    //create an mobj to write to 
    long n = mobj_write(&vn->vn_mobj, pos, len, buf);
    if (n > 0 && pos + n > vn->vn_len) {
        vn->vn_len = pos + n;
        node->inode.svi_un.svi_size = vn->vn_len;
        node->dirtied_inode = 1;
    }
    if (node->dirtied_inode) {                
        //dirtied inode 
        char b[SV_BLOCK_SIZE];
        ZERO(b, sizeof b);
        memcpy(b, &node->inode, sizeof(svfs_inode_t));
        write_disk_block(1 + node->inode.svi_number, b);
        node->dirtied_inode = 0;
    }
    return 0;
}

/*
 * Creates a new entry for a file (e.g., a call to "touch") for a file that
 * does not yet exist. Creates the file in the provided directory with the
 * the provided name and passes the newly created vnode to the out parameter.
 * Returns 0 on success, -1 on failure.
 *
 * TODO: implement me!
 *
 * Hints:
 *   - don't forget to add the newly created vnode to any global tracking
 *     mechanisms!
 */
long svfs_mknod(vnode_t *dir, const char *name, long namelen, vnode_t **out) {
    //if not a directory so cant make 
    if (dir->vn_mode != DIRECTORY) return -1;
    //if invalid inputs 
    if (namelen <= 0 || namelen > NAME_LEN) return -1;
    if (svfs_find_dirent((svfs_node_t *)dir, name, namelen, NULL) == 0) return -1;

    //allocate inode 
    long ino = svfs_alloc_inode(&svfs_instance);
    if (ino < 0) return -1;

    //create vnode and insert, allocating memory unless not possible through fs node
    fs_t *fs = dir->vn_fs;
    svfs_node_t *n = buddy_obj_alloc(sizeof(svfs_node_t));
    if (!n) return -1;
    ZERO(n, sizeof *n);
    n->inode.svi_number = ino;
    svfs_read_vnode(fs, &n->vnode);
    spinlock_lock(&fs->vnode_list_mutex);
    list_insert(&fs->vnode_list, &n->vnode.vn_link);
    spinlock_unlock(&fs->vnode_list_mutex);

    //allocate space for following chiild directory 
    dirent_t e;                           
    ZERO(&e, sizeof e);
    e.d_ino = ino;
    e.d_off = dir->vn_len + sizeof e;
    memcpy(e.d_name, name, namelen);
    fflush(stdout);
    if (svfs_write(dir, dir->vn_len, &e, sizeof e) != (long)sizeof e) return -1;

    *out = &n->vnode;
    return 0;
}

/*
 * Creates a new entry for a directory for a file that does not yet exist.
 * Creates the file in the provided directory with theprovided name and passes
 * the newly created vnode to the out parameter.  Returns 0 on success, -1 on
 * failure.
 *
 * TODO: implement me!
 *
 * Hints:
 *   - don't forget to add the newly created vnode to any global tracking
 *     mechanisms!
 */
long svfs_mkdir(vnode_t *dir, const char *name, long namelen, vnode_t **out) {
    //make corresponding vnode unless not possible 
    vnode_t *v;
    if (svfs_mknod(dir, name, namelen, &v) < 0) return -1;

    v->vn_mode = DIRECTORY;
    v->vn_ops  = &svfs_dir_vops;

    //root and parent directory need to allocated and written over 
    dirent_t e[2];
    ZERO(&e, sizeof e);
    e[0].d_ino = ((svfs_node_t *)v)->inode.svi_number;
    e[0].d_off = sizeof(dirent_t);
    strcpy(e[0].d_name, ".");
    e[1].d_ino = ((svfs_node_t *)dir)->inode.svi_number;
    e[1].d_off = 2 * sizeof(dirent_t);
    strcpy(e[1].d_name, "..");
    if (svfs_write(v, 0, e, sizeof e) != (long)sizeof e) return -1;
    fflush(stdout);
    *out = v;
    return 0;
}

/*
 * Search for a given entry within a directory. If found, entry is passed back
 * via the out pointer. Returns 0 on success, -1 on failure.
 *
 * TODO: implement me!
 *
 * Hints:
 *   - recall that the data in a directory is a series of dirents (defined in
 *     dirent.h)
 *   - what happens if we can't find the directory?
 */
long svfs_lookup(vnode_t *dir, const char *name, long namelen, vnode_t **out) {
    if (dir->vn_mode != DIRECTORY) return -1;
    svfs_node_t found;
    ZERO(&found, sizeof found);
    if (svfs_find_dirent((svfs_node_t *)dir, name, namelen, &found) < 0) {
        return -1;
    }
    long ino = found.inode.svi_number;
    //iterate through lisst of nodes
    fs_t *fs = dir->vn_fs;
    spinlock_lock(&fs->vnode_list_mutex);
    for (list_link_t *l = fs->vnode_list.head; l; l = l->next) {
        vnode_t *v = (vnode_t *)l->parent;
        if (((svfs_node_t *)v)->inode.svi_number == ino) {
            *out = v;
            spinlock_unlock(&fs->vnode_list_mutex);
            return 0;
        }
    }
    //set to the node
    svfs_node_t *n = buddy_obj_alloc(sizeof(svfs_node_t));
    if (!n) { spinlock_unlock(&fs->vnode_list_mutex); return -1; }
    ZERO(n, sizeof *n);
    n->inode.svi_number = ino;
    svfs_read_vnode(fs, &n->vnode);
    list_insert(&fs->vnode_list, &n->vnode.vn_link);
    *out = &n->vnode;
    spinlock_unlock(&fs->vnode_list_mutex);
    return 0;
}
/*
 * Retrieve the directory entry at the location specified by pos in the
 * provided directory. Return 0 on success, -1 on failure.
 *
 * TODO: implement me!
 *
 * Hints:
 *   - index the data associated with the directory
 *   - what happens if pos is not aligned to the dirent?
 */
long svfs_readdir(vnode_t *vnode, long pos, dirent_t **d) {
    //if node is not directory or other invalid iputs 
    static dirent_t cur;                   
    if (vnode->vn_mode != DIRECTORY) return -1;
    //position is incorrect 
    if (pos < 0 || pos % (long)sizeof(dirent_t) != 0) return -1;  
    if (pos >= vnode->vn_len) return -1;                               
    //if the mobj directory point given is not an actual dirent
    if (mobj_read(&vnode->vn_mobj, pos, sizeof cur, (char *)&cur) != (long)sizeof cur)
        return -1;
    *d = &cur;
    return 0;
}

/*
 * Read the data associated with a file from disk. Return 0 on success, -1 on
 * error.
 *
 * TODO: implement me!
 *
 * Hints:
 *   - are there helper functions that can help us out?
 *   - how do we access these helpers?
 */
long svfs_read_pframe(vnode_t *vnode, long pagenum, pframe_t **pfp) {
    //check valid input
    svfs_node_t *node = (svfs_node_t *)vnode;
    svfs_inode_t *in = &node->inode;
    long per = SV_BLOCK_SIZE / sizeof(long) - 1;      
    if (pagenum < 0) return -1;

    long tbuf[SV_BLOCK_SIZE / sizeof(long)];
    long *slot, hops = 0, idx = 0;
    int final;
    //direct to the corresponding slot to read 
    if (pagenum < SV_NDIRECT_BLKS) {
        slot = &in->svi_direct_blocks[pagenum]; 
        final = 1;
    } else {
        //need to re traverse 
        long m = pagenum - SV_NDIRECT_BLKS;
        hops = m / per; 
        idx = m % per;
        slot = &in->svi_indirect_block; 
        final = 0;
    }
    //keep reading blocks until we reach the end 
    while (*slot !=0 && !final){
        read_disk_block(*slot, (char *)tbuf);
        if (hops > 0) { 
            slot = &tbuf[per]; 
            hops--; 
        }
        else { 
            slot = &tbuf[idx]; 
            final = 1; 
        }
    }
    long blk = *slot;          

    //pframe allocation
    pframe_t *pf = buddy_obj_alloc(sizeof(pframe_t));
    if (!pf) return -1;
    ZERO(pf, sizeof *pf);
    pf->pf_pagenum = pagenum;
    pf->pf_addr = pf->bytes;
    if (blk != 0) read_disk_block(blk, pf->bytes);

    //nsert pframe 
    list_link_init(&pf->pf_link, pf);
    spinlock_lock(&vnode->vn_mobj.mo_mutex); 
    list_insert(&vnode->vn_mobj.mo_pframes, &pf->pf_link);
    spinlock_unlock(&vnode->vn_mobj.mo_mutex);
    *pfp = pf;
    return 0;
}

/*
 * Write pframe to disk. Return 0 on success, -1 on error.
 *
 * TODO: implement me!
 */
long svfs_write_pframe(vnode_t *vnode, pframe_t *pf) {
    //allocate corresponding local variables, check pagenum is valid 
    svfs_node_t *node = (svfs_node_t *)vnode;
    svfs_inode_t *in = &node->inode;
    long per = SV_BLOCK_SIZE / sizeof(long) - 1;
    long pagenum = pf->pf_pagenum;
    if (pagenum < 0) {
        return -1;
    }
    //allocate buffer to write to, check if we need to retraverse 
    long tbuf[SV_BLOCK_SIZE / sizeof(long)];
    char buf[SV_BLOCK_SIZE];
    long *slot; 
    long cont = 0; //hold slot
    long hops = 0; 
    long idx = 0;        
    int final;
    if (pagenum < SV_NDIRECT_BLKS) {
        slot = &in->svi_direct_blocks[pagenum]; 
        final = 1;
    } else { //need to retraverse
        long m = pagenum - SV_NDIRECT_BLKS;
        hops = m / per; 
        idx = m % per;
        slot = &in->svi_indirect_block; final = 0;
    }
    for (;;) {
        if (*slot == 0) {
            long newb;
            svfs_super_t *s = &svfs_instance.svfs_super;
            spinlock_lock(&svfs_instance.svfs_mutex);
            if (s->svs_nfree > 1) {
                long nf = s->svs_nfree - 1;
                s->svs_nfree = nf;
                newb = s->svs_free_blocks[nf];
            } else if (s->svs_free_blocks[0] == 0) {
                newb = -1;
            } else {
                newb = s->svs_free_blocks[0];
                long nd[SV_NFBLKS_PER_NODE + 1];
                read_disk_block(newb, buf);
                memcpy(nd, buf, sizeof nd);
                s->svs_nfree = nd[0];
                memcpy(s->svs_free_blocks, nd + 1, sizeof s->svs_free_blocks);
            }
            if (newb > 0) {
                ZERO(buf, sizeof buf);
                memcpy(buf, s, sizeof *s);
                write_disk_block(SV_SUPER_BLOCK, buf);
            }
            spinlock_unlock(&svfs_instance.svfs_mutex);
            if (newb < 0) {
                if (node->dirtied_inode) {
                    ZERO(buf, sizeof buf);
                    memcpy(buf, in, sizeof *in);
                    write_disk_block(1 + in->svi_number, buf);
                    node->dirtied_inode = 0;
                }
                return -1;
            }
            ZERO(buf, sizeof buf);
            write_disk_block(newb, buf);
            *slot = newb;
            if (cont == 0) node->dirtied_inode = 1;
            else write_disk_block(cont, (char *)tbuf);
        }
        if (final) break;
        cont = *slot;
        read_disk_block(cont, (char *)tbuf);
        if (hops > 0) { slot = &tbuf[per]; hops--; }
        else          { slot = &tbuf[idx]; final = 1; }
    }
    write_disk_block(*slot, pf->bytes);

    if (node->dirtied_inode) {                         
        ZERO(buf, sizeof buf);
        memcpy(buf, in, sizeof *in);
        write_disk_block(1 + in->svi_number, buf);
        node->dirtied_inode = 0;
    }
    return 0;
}