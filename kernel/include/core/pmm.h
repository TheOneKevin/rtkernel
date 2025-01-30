#pragma once

#include "cxx/linked_list.h"
namespace core::pmm {

   struct Page final : cxx::IntrusiveListNode<Page> {};

   void init();

   // FIXME(kevin): Implement this properly next assignment.
   void* alloc_page();

} // namespace core::pmm
