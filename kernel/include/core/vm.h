#pragma once

#include <cxx/linked_list.h>
#include <cxx/units.h>
#include <libkernel/status.h>

#include "cxx/string.h"
#include "platform/mmu.h"

// Forward declarations
namespace loader {
   struct LoaderData;
}

namespace core::mem {

   struct AddressSpace;
   struct Page;

   /**
    * @brief
    * Per-page structure, entry in PFN DB. Keeps track of allocated pages.
    */
   struct Page final : cxx::IntrusiveListNode<Page> {
      uint64_t flags;
   };

   /// @brief Alias data structure for a list of mem::Pages
   using PageList = cxx::IntrusiveList<core::mem::Page>;

   /// @brief The VMO for the initrd
   [[maybe_unused]] static const PageList* get_initrd_vmo() {
      extern PageList InitrdVmo;
      return &InitrdVmo;
   }

   /// @brief The VMO for device memory
   [[maybe_unused]] static const PageList* get_device_vmo() {
      extern PageList DeviceVmo;
      return &DeviceVmo;
   }

   /// @brief Converts a list of table indices to their virtual address
   /// @param prefix 0 or 0xFFFF
   /// @param l0 L0 table index
   /// @param l1 L1 table index
   /// @param l2 L2 table index
   /// @param l3 L3 table index
   /// @return The virtual address pointed to by the L3 table slot
   constexpr auto idx_to_va(uint64_t prefix, uint64_t l0, uint64_t l1, uint64_t l2, uint64_t l3) {
      return (prefix << 48) | (l0 << 39) | (l1 << 30) | (l2 << 21) | (l3 << 12);
   }

   /**
    * @brief
    * Represents an allocated virtual memory region
    */
   struct Region final : cxx::IntrusiveListNode<Region> {
      friend struct AddressSpace;

   public:
      struct Flags {
         uint8_t readable : 1 = 0;
         uint8_t writable : 1 = 0;
         uint8_t executable : 1 = 0;
         uint8_t shared : 1 = 0;
         uint8_t can_grow : 1 = 0;
         uint8_t grows_down : 1 = 0;
         uint8_t is_device : 1 = 0;
      };
      char const* name() const { return name_; }
      void dump() const;

   private:
      Region(uint64_t base, uint64_t size, Flags flags, char const* name)
            : pages_{}, base_{base}, size_{size}, flags_{flags} {
         cxx::strncpy(this->name_, name, 64);
         this->name_[63] = 0;
      }
      cxx::IntrusiveList<Page> const* pages_;
      uint64_t base_;
      uint64_t size_;
      Flags flags_;
      char name_[64];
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
      Result<Region*> add_region(char const* name, uint64_t base, uint64_t size,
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
      Result<Region*> add_region(char const* name, uint64_t base, PageList const* vmo,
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
   Result<void> map(uint64_t va, platform::mmu::PageDescriptor pa, PageList& out);
   platform::mmu::PageDescriptor traverse(uint64_t va);

   [[maybe_unused]] static Page* phys_to_pfn(uint64_t phys) {
      extern Page* pfndb_arr_start;
      return &pfndb_arr_start[phys / 4_KiB];
   }

   [[maybe_unused]] static void free_page(Page* page) {
      extern PageList pfndb_freelist;
      pfndb_freelist.push_back(page);
   }

   [[maybe_unused]] static void free_pages(PageList pages) {
      extern PageList pfndb_freelist;
      pfndb_freelist.append(cxx::move(pages));
   }

} // namespace core::mem
