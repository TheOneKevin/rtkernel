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
      auto get_pheaders() { return pheader_wrapper{phdr, img->e_phnum}; }

   private:
      Parser() {}
      elf64_shdr_t* find_section(const char* name);
      elf64_addr_t get_symbol_addr(elf64_addr_t addr);
      char* get_symbol_name(elf64_addr_t addr);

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
            iterator(elf64_phdr_t* hdr) : hdr_{hdr} {}
            iterator& operator++() {
               hdr_++;
               return *this;
            }
            bool operator==(const iterator& a) const { return hdr_ == a.hdr_; }
            bool operator!=(const iterator& a) const { return hdr_ != a.hdr_; }
            elf64_phdr_t& operator*() const { return *hdr_; }

         private:
            elf64_phdr_t* hdr_;
         };

      public:
         pheader_wrapper(elf64_phdr_t* hdr, uint16_t limit) : hdr_{hdr}, limit_{limit} {}
         iterator begin() const { return iterator{hdr_}; }
         iterator end() const { return iterator{&hdr_[limit_]}; }

      private:
         elf64_phdr_t* hdr_;
         uint16_t limit_;
      };
   };

} // namespace elf
