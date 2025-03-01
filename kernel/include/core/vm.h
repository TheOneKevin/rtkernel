#pragma once

#include <cxx/linked_list.h>
#include <cxx/string.h>
#include <cxx/units.h>
#include <libkernel/status.h>

#include "core/constants.h"
#include "cxx/utility.h"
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
   [[maybe_unused]]
   static PageList* get_initrd_vmo() {
      extern PageList InitrdVmo;
      return &InitrdVmo;
   }

   /// @brief The VMO for the performance monitor
   [[maybe_unused]]
   static PageList* get_perf_vmo() {
      extern PageList PerfVmo;
      return &PerfVmo;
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
         /// @brief Set if all pages in the region are readable. Implicitly
         /// set if writable or executable is set.
         uint8_t readable : 1 = 0;
         /// @brief Set if all pages in the region are writable.
         uint8_t writable : 1 = 0;
         /// @brief Set if all pages in the region are executable.
         uint8_t executable : 1 = 0;
         /// @brief Set if the pages are backed by a shared VMO.
         uint8_t shared : 1 = 0;
         /// @brief Set if no pages of the region are initially committed.
         uint8_t lazy_commit : 1 = 0;
         /// @brief Set if the region should expand downwards.
         /// FIXME(kevin): This does not have the desired behaviour yet.
         uint8_t grows_down : 1 = 0;
         /// @brief Set if the region memory attribute type is "Device".
         uint8_t is_device : 1 = 0;
      };
      /// @return Returns a read-only pointer to the name of this region.
      char const* name() const { return name_; }
      /// @brief Dumps the region to the kernel log.
      void dump() const;
      /// @return Returns the pair of addresses [start, end) representing the range
      auto range() const { return cxx::pair<uint64_t, uint64_t>{base_, base_ + size_}; }
      /// @brief Grab the flags for this region
      auto flags() const { return flags_; }
      /// @brief Commits the page at `address` to the region, if the region
      /// supports lazy commits. The TLB is then flushed for the address.
      Result<void> commit(uint64_t address);
      /// @brief Activates this region's mappings
      void activate(bool flush);

   private:
      /// @brief Private ctor that only AddressSpace can use
      Region(uint64_t base, uint64_t size, Flags flags, char const* name)
            : pages_{}, base_{base}, size_{size}, flags_{flags} {
         cxx::strncpy(this->name_, name, 64);
         this->name_[63] = 0;
      }

      /// @brief Helper to grab the PD for the region given a physical address
      /// with the permission flags pre-populated
      platform::mmu::PageDescriptor get_page_descriptor(uint64_t phys);

   private:
      cxx::IntrusiveList<Page>* pages_;
      uint64_t base_;
      uint64_t size_;
      Flags flags_;
      AddressSpace* aspace_;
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
       * Adds a new virtual address range to the address space, backed by a set
       * of non-shared allocated pages (unless the region is device memory).
       *
       * @param name The human-readable name of the region.
       * @param range The virtual address range of the region
       * @param flags Flags of the region, see Region::Flags
       * @return Result<Region*> The region if success. Otherwise the E:: code.
       */
      Result<Region*> add_region(char const* name, Range range, Region::Flags flags);

      /**
       * @brief
       * Adds a new virtual address range backed by a set of pre-allocated
       * physical pages (the VMO) to be committed in-list-order to the region.
       *
       * @param name The human-readable name of the region.
       * @param base The virtual address offset of the region.
       * @param vmo The ordered list of physical pages to commit to the region.
       * @param flags Flags of the region, see Region::Flags
       * @return Result<Region*> The region if success. Otherwise the E:: code.
       */
      Result<Region*> add_region(char const* name, uint64_t base, PageList* vmo,
                                 Region::Flags flags);

      /**
       * @brief Activates all the regions in the address space
       */
      void activate();

      /**
       * @brief Gets the physical address for the L0 table.
       */
      auto l0_address() const { return l0table_; }

      auto begin() const { return regions_.begin(); }
      auto end() const { return regions_.end(); }

   private:
      cxx::IntrusiveList<Region> regions_;
      cxx::IntrusiveList<Page> mmu_pages_;
      uint64_t l0table_;
   };

   void init(loader::LoaderData& args);
   Result<uint64_t> alloc_page(PageList& out);
   Result<void> map(uint64_t va, platform::mmu::PageDescriptor pa, PageList& out);
   platform::mmu::PageDescriptor traverse(uint64_t va);

   [[maybe_unused]]
   static Page* phys_to_pfn(uint64_t phys) {
      extern Page* pfndb_arr_start;
      return &pfndb_arr_start[phys / 4_KiB];
   }

   [[maybe_unused]]
   static void free_page(Page* page) {
      extern PageList pfndb_freelist;
      pfndb_freelist.push_back(page);
   }

   [[maybe_unused]]
   static void free_pages(PageList pages) {
      extern PageList pfndb_freelist;
      pfndb_freelist.append(cxx::move(pages));
   }

} // namespace core::mem
