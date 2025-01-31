#pragma once

#include "cxx/linked_list.h"
namespace core::pmm {

   struct Page final : cxx::IntrusiveListNode<Page> {
      uint64_t flags;
   };

   void init();

   // FIXME(kevin): Implement this properly next assignment.
   void* alloc_page();

} // namespace core::pmm
