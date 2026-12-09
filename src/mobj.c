#include "mobj.h"

#include "pframe.h"
#include "util/string.h"

/*
 * TODO: implement me!
 *
 * Hints:
 *   - when we write the ops, we want to make sure that we copy the value
 *     of the parameters into the space that we've been provided
 */
void mobj_create(mobj_t *o, mobj_ops_t *ops) {
    //initialize all fields 
    o->mo_ops = *ops;                
    list_init(&o->mo_pframes);
    spinlock_init(&o->mo_mutex);
    o->parent = NULL;
}

/*
 * TODO: implement me!
 *
 * Hints:
 *   - in this function, where do we search for frame?
 *   - if we don't find the frame, set the pfp to NULL
 */
void mobj_find_pframe(mobj_t *o, long pagenum, pframe_t **pfp) {
    *pfp = NULL;
    //iterate through list of frames from parent 
    for (list_link_t *l = o->mo_pframes.head; l != NULL; l = l->next) {
        pframe_t *pf = (pframe_t *)l->parent; 
        if (pf->pf_pagenum == pagenum) {
            *pfp = pf;
            return;
        }
    }
    

}

/*
 * TODO: implement me!
 *
 * Hints:
 *   - the frame might be in our list already...
 *   - we have access to a function to read the pframe from disk!
 *   - check how we get data from disk in sys/disk/disk.{h,c}...
 */
void mobj_get_pframe(mobj_t *o, long pagenum, pframe_t **pfp) {
    mobj_find_pframe(o, pagenum, pfp);
    // check if already in list
    if (*pfp) {
        return; 
    }              
    //if it doesnt exist 
    if (o->mo_ops.read_pframe(o, pagenum, pfp) < 0)
        *pfp = NULL; 
}

/*
 * TODO: implement me!
 *
 * Hints:
 *   - pos describes where to read from in terms of bytes
 *   - len is the maximum number of bytes to read... when can we not read all
 *     of the way up to len?
 *   - save what we read to buf
 */
long mobj_read(mobj_t *o, long pos, long len, char *buf) {
    long done = 0;
    // what happens when we arent at the length 
    while (done < len) {
        long pagenum = (pos + done) / FRAME_LEN;
        long off     = (pos + done) % FRAME_LEN;
        long n       =  FRAME_LEN - off;
        if (n > len - done) {
            n = len - done;
        }

        pframe_t *pf;
        mobj_get_pframe(o, pagenum, &pf);
        //what we cant read
        if (!pf) {
            break;   
        }         
        memcpy(buf + done, (char *)pf->pf_addr + off, n);
        done += n;
    }
    return done;
    //final data block pointing to other data blocks of free memory or where file can be found 
}

/*
 * TODO: implement me!
 *
 * Hints:
 *   - pos describes where to write to in terms of bytes
 *   - len is the maximum number of bytes to write... when can we not read all
 *     of the way up to len?
 *   - save what we read to buf
 */
long mobj_write(mobj_t *o, long pos, long len, const char *buf) {
    long done = 0;
    while (done < len) {
        long pagenum = (pos + done) / FRAME_LEN;
        long off     = (pos + done) % FRAME_LEN;
        long n       = FRAME_LEN - off;
        if (n > len - done) {
            n = len - done;
        }

        pframe_t *pf;
        mobj_get_pframe(o, pagenum, &pf);
        if (!pf) {
            break;
        }
        //keep writing until we hit the end 
        memcpy((char *)pf->pf_addr + off, buf + done, n);
        if (o->mo_ops.write_pframe(o, pf) < 0) {
            break;
        }

        done += n;
    }
    return done;
}

/*
 * TODO: implement me!
 *
 * Hints:
 *   - make sure that disk is up to date in the places that we care about!
 */
void mobj_flush(mobj_t *o) {
    //should already be flushed when we write to.... 
    (void)o;
}
