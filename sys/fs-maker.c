#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define SV_SUPER_BLOCK 0
#define SV_NFBLKS_PER_NODE 30
#define SV_BLOCK_SIZE 4096
#define SV_NDIRECT_BLKS 28
#define SV_MAGIC_NO 134
#define NAME_LEN 24

#define NUM_INODES 32
#define NUM_DATA_BLOCKS 128
#define ROOT_INODE 0
#define FIRST_INODE_BLK 1
#define FIRST_DATA_BLK (FIRST_INODE_BLK + NUM_INODES)  

typedef struct svfs_super {
    long svs_magic, svs_free_inode, svs_nfree;
    long svs_free_blocks[SV_NFBLKS_PER_NODE];
    long svs_root_inode, svs_num_inodes, svs_version;
} svfs_super_t;

typedef struct svfs_inode {
    union { long svi_next_free; long svi_size; } svi_un;
    long svi_number, svi_count;
    long svi_direct_blocks[SV_NDIRECT_BLKS];
    long svi_indirect_block;
} svfs_inode_t;

typedef struct dirent {
    long d_ino, d_off;
    char d_name[NAME_LEN + 1];
} dirent_t;

typedef struct { long nfree; long free[SV_NFBLKS_PER_NODE]; } free_node_t;

static int fd;

static void write_block(long blk, const void *buf, size_t len) {
    //write blocks helper function 
    char block[SV_BLOCK_SIZE] = {0};
    memcpy(block, buf, len);
    if (pwrite(fd, block, SV_BLOCK_SIZE, (off_t)blk * SV_BLOCK_SIZE) != SV_BLOCK_SIZE) {
        perror("pwrite"); exit(1);
    }
}

int main(int argc, char **argv) {
    fd = open(argv[1], O_RDWR);
    //file fail 
    if (fd < 0) { 
        perror("open"); 
        return 1; 
    }
    //check file status 
    struct stat st;
    if (fstat(fd, &st) < 0) { 
        perror("fstat"); 
        return 1; 
    }
    //check block size 
    if (st.st_size % SV_BLOCK_SIZE) {  
        return 1; 
    }

    long nblocks = st.st_size / SV_BLOCK_SIZE;
    if (nblocks != 1 + NUM_INODES + NUM_DATA_BLOCKS) {
        return 1;
    }
    long root_blk = FIRST_DATA_BLK;

   
    svfs_super_t sb;
    memset(&sb, 0, sizeof sb);
    sb.svs_magic = SV_MAGIC_NO;
    sb.svs_num_inodes = NUM_INODES;
    sb.svs_root_inode = ROOT_INODE;
    sb.svs_version = 1;
    sb.svs_free_blocks[0] = 0;
    sb.svs_nfree = 1;
    //iterate through the blocks, set the memory, free blocks 
    for (long b = nblocks - 1; b > root_blk; b--) {
        if (sb.svs_nfree == SV_NFBLKS_PER_NODE) {
            free_node_t node;
            memset(&node, 0, sizeof node);
            node.nfree = sb.svs_nfree;
            memcpy(node.free, sb.svs_free_blocks, sizeof node.free);
            write_block(b, &node, sizeof node);
            memset(sb.svs_free_blocks, 0, sizeof sb.svs_free_blocks);
            sb.svs_free_blocks[0] = b;
            sb.svs_nfree = 1;
        } else {
            sb.svs_free_blocks[sb.svs_nfree++] = b;
        }
    }

   //set inodes 
    for (long i = 0; i < NUM_INODES; i++) {
        svfs_inode_t ino;
        memset(&ino, 0, sizeof ino);
        ino.svi_number = i;
        ino.svi_count = 0;
        ino.svi_un.svi_next_free = (i + 1 < NUM_INODES) ? i + 1 : 0;

        if (i == ROOT_INODE) {                
            ino.svi_count = 1;
            ino.svi_un.svi_size = 2 * sizeof(dirent_t);
            ino.svi_direct_blocks[0] = root_blk;
        }
        write_block(FIRST_INODE_BLK + i, &ino, sizeof ino);
    }
    sb.svs_free_inode = ROOT_INODE + 1;       

    dirent_t ents[2];
    memset(ents, 0, sizeof ents);
    ents[0].d_ino = ROOT_INODE; ents[0].d_off = sizeof(dirent_t);
    strcpy(ents[0].d_name, ".");
    ents[1].d_ino = ROOT_INODE; ents[1].d_off = 2 * sizeof(dirent_t);
    strcpy(ents[1].d_name, "..");
    write_block(root_blk, ents, sizeof ents);

    write_block(SV_SUPER_BLOCK, &sb, sizeof sb);  
    close(fd);
    return 0;
}