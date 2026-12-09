#define _GNU_SOURCE
#include "elf_loader.h"

#include <dlfcn.h>    // dlsym: find libc symbols already loaded in this process
#include <elf.h>      // Elf64_* structures
#include <stdio.h>    // fprintf for load errors
#include <string.h>   // memcpy
#include <sys/mman.h> // mmap the segments at their link addresses

#define LOADER_PAGE 4096UL

// the region elf_load_image mapped, so we can check addresses and unmap
static unsigned long loaded_start;
static unsigned long loaded_end;

static unsigned long page_down(unsigned long a) { return a & ~(LOADER_PAGE - 1); }
static unsigned long page_up(unsigned long a) { return (a + LOADER_PAGE - 1) & ~(LOADER_PAGE - 1); }

static int check_header(const char *image, long len)
{
    const Elf64_Ehdr *eh = (const Elf64_Ehdr *) image;

    if (len < (long) sizeof(Elf64_Ehdr) || memcmp(eh->e_ident, ELFMAG, SELFMAG) != 0) {
        fprintf(stderr, "elf: not an ELF file\n");
        return -1;
    }
    if (eh->e_ident[EI_CLASS] != ELFCLASS64 || eh->e_machine != EM_X86_64) {
        fprintf(stderr, "elf: not an x86-64 binary (our kernel only runs x86-64 code)\n");
        return -1;
    }
    if (eh->e_type != ET_EXEC) {
        fprintf(stderr, "elf: binary is position independent; rebuild it with -fno-pie -no-pie\n");
        return -1;
    }
    if (eh->e_phoff + (unsigned long) eh->e_phnum * sizeof(Elf64_Phdr) > (unsigned long) len) {
        fprintf(stderr, "elf: program headers run past the end of the file\n");
        return -1;
    }
    return 0;
}

// fill one relocation entry using the symbol of the same name in our own libc
static int apply_rela(const Elf64_Rela *r, const Elf64_Sym *symtab, const char *strtab)
{
    unsigned long type = ELF64_R_TYPE(r->r_info);
    const Elf64_Sym *sym = &symtab[ELF64_R_SYM(r->r_info)];
    const char *name = strtab + sym->st_name;
    void *where = (void *) r->r_offset;
    void *value = NULL;

    if (type == R_X86_64_NONE) {
        return 0;
    }
    if (type == R_X86_64_RELATIVE) {
        // non-PIE: load bias is 0, so the value is just the addend
        *(unsigned long *) where = (unsigned long) r->r_addend;
        return 0;
    }

    if (ELF64_R_SYM(r->r_info) != 0) {
        value = dlsym(RTLD_DEFAULT, name);
        if (value == NULL && ELF64_ST_BIND(sym->st_info) != STB_WEAK) {
            fprintf(stderr, "elf: cannot resolve symbol %s\n", name);
            return -1;
        }
    }

    switch (type) {
    case R_X86_64_JUMP_SLOT: // printf@plt etc: jump straight to libc
    case R_X86_64_GLOB_DAT:  // address of a libc object (weak ones may be 0)
        *(unsigned long *) where = (unsigned long) value;
        return 0;
    case R_X86_64_64:
        *(unsigned long *) where = (unsigned long) value + r->r_addend;
        return 0;
    case R_X86_64_COPY:
        // stdin/stdout/stderr: the binary keeps its own copy of the variable,
        // so copy our libc's current value (the FILE *) into it
        if (value != NULL) {
            memcpy(where, value, sym->st_size);
        }
        return 0;
    default:
        fprintf(stderr, "elf: unsupported relocation type %lu for %s\n", type, name);
        return -1;
    }
}

static int relocate(const Elf64_Dyn *dyn)
{
    const Elf64_Sym *symtab = NULL;
    const char *strtab = NULL;
    const Elf64_Rela *rela = NULL, *jmprel = NULL;
    unsigned long relasz = 0, pltrelsz = 0;

    // non-PIE: every d_ptr is already an absolute address in the mapped image
    for (; dyn->d_tag != DT_NULL; dyn++) {
        switch (dyn->d_tag) {
        case DT_SYMTAB:   symtab = (const Elf64_Sym *) dyn->d_un.d_ptr; break;
        case DT_STRTAB:   strtab = (const char *) dyn->d_un.d_ptr; break;
        case DT_RELA:     rela = (const Elf64_Rela *) dyn->d_un.d_ptr; break;
        case DT_RELASZ:   relasz = dyn->d_un.d_val; break;
        case DT_JMPREL:   jmprel = (const Elf64_Rela *) dyn->d_un.d_ptr; break;
        case DT_PLTRELSZ: pltrelsz = dyn->d_un.d_val; break;
        default: break;
        }
    }
    if ((rela || jmprel) && (symtab == NULL || strtab == NULL)) {
        fprintf(stderr, "elf: relocations without a symbol table\n");
        return -1;
    }

    for (unsigned long i = 0; rela && i < relasz / sizeof(Elf64_Rela); i++) {
        if (apply_rela(&rela[i], symtab, strtab) < 0) return -1;
    }
    for (unsigned long i = 0; jmprel && i < pltrelsz / sizeof(Elf64_Rela); i++) {
        if (apply_rela(&jmprel[i], symtab, strtab) < 0) return -1;
    }
    return 0;
}

long elf_load_image(const char *image, long len)
{
    const Elf64_Ehdr *eh = (const Elf64_Ehdr *) image;
    const Elf64_Phdr *ph;
    const Elf64_Dyn *dyn = NULL;
    unsigned long lo = ~0UL, hi = 0;

    if (loaded_end != 0) {
        fprintf(stderr, "elf: an image is already loaded\n");
        return -1;
    }
    if (check_header(image, len) < 0) {
        return -1;
    }
    ph = (const Elf64_Phdr *) (image + eh->e_phoff);

    // one mapping that spans every PT_LOAD (segments can share a page)
    for (int i = 0; i < eh->e_phnum; i++) {
        if (ph[i].p_type != PT_LOAD) continue;
        if (ph[i].p_offset + ph[i].p_filesz > (unsigned long) len) {
            fprintf(stderr, "elf: segment %d runs past the end of the file\n", i);
            return -1;
        }
        if (page_down(ph[i].p_vaddr) < lo) lo = page_down(ph[i].p_vaddr);
        if (page_up(ph[i].p_vaddr + ph[i].p_memsz) > hi) hi = page_up(ph[i].p_vaddr + ph[i].p_memsz);
    }
    if (hi == 0) {
        fprintf(stderr, "elf: no loadable segments\n");
        return -1;
    }

    // read/write/execute: we have no per-process page tables yet, and the
    // binary was built with -z execstack
    void *m = mmap((void *) lo, hi - lo, PROT_READ | PROT_WRITE | PROT_EXEC,
                   MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
    if (m == MAP_FAILED || (unsigned long) m != lo) {
        fprintf(stderr, "elf: address 0x%lx is taken; link the binary somewhere else\n", lo);
        if (m != MAP_FAILED) munmap(m, hi - lo);
        return -1;
    }

    // copy file bytes into place; the rest of each segment (.bss) stays zero
    for (int i = 0; i < eh->e_phnum; i++) {
        if (ph[i].p_type == PT_LOAD) {
            memcpy((void *) ph[i].p_vaddr, image + ph[i].p_offset, ph[i].p_filesz);
        } else if (ph[i].p_type == PT_DYNAMIC) {
            dyn = (const Elf64_Dyn *) ph[i].p_vaddr;
        }
    }

    loaded_start = lo;
    loaded_end = hi;

    if (dyn != NULL && relocate(dyn) < 0) {
        elf_unload_image();
        return -1;
    }
    return 0;
}

int elf_addr_is_code(unsigned long addr)
{
    if (loaded_end == 0 || addr < loaded_start || addr >= loaded_end) {
        return 0;
    }
    // the caller frees the file buffer after loading, so read the program
    // headers from the mapped copy of the first segment instead
    const Elf64_Ehdr *eh = (const Elf64_Ehdr *) loaded_start;
    const Elf64_Phdr *ph = (const Elf64_Phdr *) (loaded_start + eh->e_phoff);
    for (int i = 0; i < eh->e_phnum; i++) {
        if (ph[i].p_type == PT_LOAD && (ph[i].p_flags & PF_X) &&
            addr >= ph[i].p_vaddr && addr < ph[i].p_vaddr + ph[i].p_memsz) {
            return 1;
        }
    }
    return 0;
}

void elf_unload_image(void)
{
    if (loaded_end != 0) {
        munmap((void *) loaded_start, loaded_end - loaded_start);
    }
    loaded_start = loaded_end = 0;
}

long elf_vaddr_to_file_offset(const char *image, long len, unsigned long addr)
{
    const Elf64_Ehdr *eh = (const Elf64_Ehdr *) image;

    if (check_header(image, len) < 0) {
        return -1;
    }
    const Elf64_Phdr *ph = (const Elf64_Phdr *) (image + eh->e_phoff);
    for (int i = 0; i < eh->e_phnum; i++) {
        if (ph[i].p_type == PT_LOAD && addr >= ph[i].p_vaddr &&
            addr < ph[i].p_vaddr + ph[i].p_filesz) {
            return (long) (addr - ph[i].p_vaddr + ph[i].p_offset);
        }
    }
    return -1;
}
