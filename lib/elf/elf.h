#pragma once

#include <libkernel/status.h>

#include "sysv_elf_abi.h"

namespace elf {

   class Parser {
   private:
      struct pheader_wrapper;

   public:
      /**
       * @brief Parse the context and get a result. Note, parsing can fail,
       * which is why this is not a constructor.
       *
       * @param img
       * @return Result<void>
       */
      static Result<Parser> parse(void const* img);

      /**
       * @brief
       * Grabs an iterable wrapper around the program headers. You can iterate
       * through all the headers using a C++ range-based for loop. For example:
       * ```cpp
       * for(auto& header : ctx.get_header()) {
       *    ...
       * }
       * ```
       *
       * @return auto A private type encapsuling the program header
       */
      auto get_pheaders() const { return pheader_wrapper{phdr, img->e_phnum}; }

      /**
       * @brief Find the the section given the virtual address of the section.
       *
       * @param va Virtual address of the section to find.
       * @return `elf64_shdr_t*` The ELF section structure.
       */
      elf64_shdr_t const* find_section_by_va(uint64_t va) const {
         elf64_half_t i = 0;
         while (i < img->e_shnum && va != shdr[i].sh_addr) i++;
         return &shdr[i];
      }

      /**
       * @brief Get the section name from the section header structure.
       *
       * @param section
       * @return char const*
       */
      char const* get_section_name(elf64_shdr_t const* section) const {
         auto sh_offset = shdr[img->e_shstrndx].sh_offset;
         auto sh_str = (char*)((uintptr_t)img + sh_offset);
         auto name = sh_str + section->sh_name;
         return name[0] == 0 ? ".null" : name;
      }

      /**
       * @brief Get the symbol name from the PC
       * 
       * @param addr The address of the symbol
       * @return char const* The name, or nullptr if not found
       */
      char const* get_symbol_name(elf64_addr_t addr);

      /**
       * @brief Get the function address from its name
       * 
       * @param name The name of the function
       * @return elf64_addr_t The address, or 0 if not found
       */
      elf64_addr_t get_func_addr(char const* name);

   private:
      Parser() {}
      elf64_shdr_t* find_section(const char* name);
      elf64_addr_t get_symbol_addr(elf64_addr_t addr);

   public:
      elf64_ehdr_t const* img;
      elf64_shdr_t* shdr;
      elf64_phdr_t* phdr;
      elf64_shdr_t* symtab;
      elf64_shdr_t* strtab;

   private:
      /**
       * @brief
       * Wrapper around the Program header, so we can iterate over them with
       * the iterator. This object is built using `get_header()`
       */
      struct pheader_wrapper {
      private:
         struct iterator {
            iterator(elf64_phdr_t const* hdr) : hdr_{hdr} {}
            iterator& operator++() {
               hdr_++;
               return *this;
            }
            bool operator==(const iterator& a) const { return hdr_ == a.hdr_; }
            bool operator!=(const iterator& a) const { return hdr_ != a.hdr_; }
            auto& operator*() const { return *hdr_; }

         private:
            elf64_phdr_t const* hdr_;
         };

      public:
         pheader_wrapper(elf64_phdr_t const* hdr, uint16_t limit) : hdr_{hdr}, limit_{limit} {}
         iterator begin() const { return iterator{hdr_}; }
         iterator end() const { return iterator{&hdr_[limit_]}; }

      private:
         elf64_phdr_t const* hdr_;
         uint16_t limit_;
      };
   };

} // namespace elf
