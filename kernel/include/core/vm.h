#pragma once

#include "cxx/linked_list.h"

namespace core::vm {

   struct AddressSpace;

   /**
    * @brief
    * A per-page structure to keep track of the pages allocated.
    */
   struct Page : cxx::IntrusiveListNode<Page*> {};

   /**
    * @brief
    * Represents an allocated virtual memory region
    */
   struct Region : cxx::IntrusiveListNode<Region*> {
      struct Capability {
         uint8_t readable : 1;
         uint8_t writable : 1;
         uint8_t executable : 1;
      };
      char name[32];
      uint64_t base;
      uint64_t size;
      Capability mmu_flags;
      cxx::IntrusiveList<Page> pages;
      cxx::IntrusiveList<Region> subregions;
   };

   /**
    * @brief
    * Represents the address space
    */
   struct AddressSpace {
      char name[32];
      Region user_region_root;
   };

} // namespace core::vm
