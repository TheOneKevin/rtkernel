#include "elf/elf.h"

#include <cxx/string.h>
#include "elf/sysv_elf_abi.h"

using elf::Parser;

char* read_section64(elf64_ehdr_t const* img, elf64_shdr_t const* shdr, int idx) {
   return (char*)((uintptr_t)img + shdr[idx].sh_offset);
}

char const* Parser::get_symbol_name(elf64_addr_t addr) {
   elf64_sym_t* sym = nullptr;
   auto* tab = (elf64_sym_t*)(symtab->sh_offset + (uintptr_t)img);
   elf64_addr_t val = 0;
   for (unsigned long i = 0; i < symtab->sh_size / sizeof(elf64_sym_t); i++) {
      if (tab[i].st_value > val && tab[i].st_value <= addr) {
         sym = &tab[i];
         val = tab[i].st_value;
      }
   }
   if (!sym) return nullptr;
   char* sh_str = (char*)(strtab->sh_offset + (uintptr_t)img);
   return &sh_str[sym->st_name];
}

elf64_addr_t Parser::get_func_addr(char const* name) {
   auto* tab = (elf64_sym_t*)(symtab->sh_offset + (uintptr_t)img);
   char* sh_str = (char*)(strtab->sh_offset + (uintptr_t)img);
   for (unsigned long i = 0; i < symtab->sh_size / sizeof(elf64_sym_t); i++) {
      auto type = tab[i].st_info & 0xf;
      if(type != 2 /* STT_FUNC */) {
         continue;
      }
      if(cxx::strcmp(name, &sh_str[tab[i].st_name]) == 0) {
         return tab[i].st_value;
      }
   }
   return 0;
}

elf64_addr_t Parser::get_symbol_addr(elf64_addr_t addr) {
   auto* tab = (elf64_sym_t*)(symtab->sh_offset + (uintptr_t)img);
   elf64_addr_t val = 0;
   for (unsigned long i = 0; i < symtab->sh_size / sizeof(elf64_sym_t); i++)
      if (tab[i].st_value > val && tab[i].st_value <= addr) val = tab[i].st_value;
   return val;
}

elf64_shdr_t* Parser::find_section(const char* name) {
   char* sh_str = read_section64(img, shdr, img->e_shstrndx);
   for (elf64_half_t i = 0; i < img->e_shnum; i++) {
      if ((name[0] == 0) && (cxx::strcmp(".null", name) == 0)) return &shdr[i];
      if (cxx::strcmp(sh_str + shdr[i].sh_name, name) == 0) return &shdr[i];
   }
   return nullptr;
}

// Determines whether a given elf header is valid.
static inline bool is_valid_elf(elf64_ehdr_t const* h) {
   return (h->e_ident[EI_MAG0] == ELFMAG0) && (h->e_ident[EI_MAG1] == ELFMAG1) &&
          (h->e_ident[EI_MAG2] == ELFMAG2) && (h->e_ident[EI_MAG3] == ELFMAG3);
}

Result<Parser> Parser::parse(void const* img) {
   Parser ctx{};
   auto* hdr = static_cast<elf64_ehdr_t const*>(img);
   if (!is_valid_elf(hdr)) {
      return E::INVALID;
   } else if (hdr->e_ident[EI_CLASS] == ELFCLASS32) {
      return E::INVALID;
   } else if (hdr->e_ident[EI_CLASS] == ELFCLASS64) {
      ctx.img = hdr;
      ctx.shdr = (elf64_shdr_t*)((uintptr_t)hdr + hdr->e_shoff);
      ctx.phdr = (elf64_phdr_t*)((uintptr_t)hdr + hdr->e_phoff);
      ctx.symtab = ctx.find_section(".symtab");
      ctx.strtab = ctx.find_section(".strtab");
      return ctx;
   } else {
      return E::INVALID;
   }
}
