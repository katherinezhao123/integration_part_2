#ifndef __ELF_LOADER_H__
#define __ELF_LOADER_H__

/*
 * Host-side helpers for turning the bytes of an ELF executable (read off our
 * disk) into code that can run inside the kernel process.
 *
 * This header deliberately includes nothing from the kernel: the .c file needs
 * <elf.h>, <sys/mman.h> and <dlfcn.h>, whose pid_t/NULL clash with
 * util/ktypes.h. Kernel code calls these through plain C types only.
 */

/*
 * Map every PT_LOAD segment of the image at the virtual address the binary was
 * linked for, copy the segment bytes in, zero .bss, and resolve the binary's
 * imports (stdin/stdout/stderr, printf, malloc, ...) against the libc that is
 * already loaded in this process.
 *
 * The image must be a non-PIE (ET_EXEC) x86-64 executable, which is what
 * -fno-pie -no-pie gives us: its addresses are fixed, so the address of main
 * found with objdump is valid once the image is loaded.
 *
 * @param image: the whole file, as read from the file system
 * @param len:   number of bytes in image
 * @returns: 0 on success, -1 on failure (a reason is printed to stderr)
 */
long elf_load_image(const char *image, long len);

/*
 * Returns 1 if addr falls inside an executable segment of the image loaded by
 * elf_load_image, else 0. Used to sanity check the hard-coded main address.
 */
int elf_addr_is_code(unsigned long addr);

/*
 * Unmap the image loaded by elf_load_image (if any).
 */
void elf_unload_image(void);

/*
 * Translate a virtual address in the image to its byte offset in the file,
 * i.e. where that address lives inside the file on our disk.
 *
 * @returns: the file offset, or -1 if addr is not backed by file bytes
 */
long elf_vaddr_to_file_offset(const char *image, long len, unsigned long addr);

#endif // __ELF_LOADER_H__
