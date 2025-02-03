#pragma once

#include <cxx/linked_list.h>
#include <libkernel/status.h>

#include "platform/mmu.h"

// Forward declarations
namespace loader {
   struct LoaderData;
}

namespace core::mem {

   struct AddressSpace;
   struct Page;

   /// @brief Alias data structure for a list of mem::Pages
   using PageList = cxx::IntrusiveList<core::mem::Page>;

   /// @brief The VMO for the initrd
   extern PageList InitrdVmo;

   /**
    * @brief
    * Per-page structure, entry in PFN DB. Keeps track of allocated pages.
    */
   struct Page final : cxx::IntrusiveListNode<Page> {
      uint64_t flags;
   };

   /**
    * @brief
    * Represents an allocated virtual memory region
    */
   struct Region final : cxx::IntrusiveListNode<Region> {
      friend struct AddressSpace;

   public:
      struct Flags {
         uint8_t readable : 1;
         uint8_t writable : 1;
         uint8_t executable : 1;
         uint8_t shared : 1;
         uint8_t can_grow : 1;
         uint8_t grows_down : 1;
      };
      char name[64];

   private:
      Region(uint64_t base, uint64_t size, Flags flags)
            : pages_{}, parent_{nullptr}, base_{base}, size_{size}, flags_{flags} {}
      cxx::IntrusiveList<Page> pages_;
      AddressSpace* parent_;
      uint64_t base_;
      uint64_t size_;
      Flags flags_;
   };

   /**
    * @brief
    * Represents the thread's address space, which is a collection of regions.
    */
   struct AddressSpace {
      friend struct Region;

   public:
      AddressSpace(Page* l0table);

      /**
       * @brief
       *
       * @param name
       * @param base
       * @param size
       * @param flags
       * @return Result<Region*>
       */
      Result<Region*> add_region(char const* name,
                                 uint64_t base,
                                 uint64_t size,
                                 Region::Flags flags);

      /**
       * @brief
       *
       * @param name
       * @param base
       * @param vmo
       * @param flags
       * @return Result<Region*>
       */
      Result<Region*> add_region(char const* name,
                                 uint64_t base,
                                 PageList& vmo,
                                 Region::Flags flags);

      /**
       * @brief Activates all the regions in the address space
       */
      void activate();

      /**
       * @brief Gets the physical address for the L0 table.
       */
      auto l0_address() const { return l0table_; }

   private:
      cxx::IntrusiveList<Region> regions_;
      cxx::IntrusiveList<Page> mmu_pages_;
      uint64_t l0table_;
   };

   void init(loader::LoaderData& args);
   Result<uint64_t> alloc_page(PageList& out);
   void map(uint64_t va, platform::mmu::PageDescriptor pa, PageList& out);

} // namespace core::mem
