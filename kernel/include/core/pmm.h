#pragma once

#include <cxx/linked_list.h>

namespace loader {
   struct LoaderData;
}

namespace core::pmm {

   /// @brief Per-page structure, entry in PFN DB
   struct Page final : cxx::IntrusiveListNode<Page> {
      uint64_t flags;
   };

   /// @brief Alias data structure for a list of pages
   using PageList = cxx::IntrusiveList<core::pmm::Page>;

   void init(loader::LoaderData&);

   // FIXME(kevin): Implement this properly next assignment.
   void* alloc_page();

} // namespace core::pmm
