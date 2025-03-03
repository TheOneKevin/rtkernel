#pragma once

#include <cxx/utility.h>
#include <stdint.h>

namespace platform::mmu {

   /**
    * @brief
    * Table descriptor for 4KiB granule and 48-bit output address.
    * Ref. D.8.3.1.1 Arm Architecture Reference Manual (DDI 0487).
    */
   struct PACKED TableDescriptor final {
      uint8_t valid : 1;
      uint8_t table : 1 = 1;
      uint16_t ignored0 : 10 = 0;
      /// @brief Page number of the physical address of the next level table
      uint64_t table_phys_addr : 36;
      uint16_t ignored1 : 11 = 0;
      /// @brief Hierarchical Privileged eXecute Never bit
      uint8_t pxn_table : 1 = 0;
      /// @brief Hierarchical Unprivileged eXecute Never bit
      uint8_t uxn_table : 1 = 0;
      /// @brief Hierarchical Access Privilege bits, see Table D8-64
      uint8_t ap_table : 2 = 0b00;
      uint8_t ignored3 : 1 = 0;
   };
   static_assert(sizeof(TableDescriptor) == 8, "TableDescriptor must be 64-bits!");

   /**
    * @brief
    * Page descriptor for 4KiB granule and 48-bit output address.
    * Ref. D.8.3.1.2 Arm Architecture Reference Manual (DDI 0487)
    */
   struct PACKED PageDescriptor final {
      uint8_t valid : 1;
      uint8_t table : 1 = 1;
      /// @brief See D8.6.1 Stage 1 memory type and Cacheability attributes
      uint8_t attr_index : 3;
      /// @brief Non-Secure: When set to 1, allow non-secure access
      uint8_t ns : 1 = 1;
      /// @brief See Table D8-63 Data access permissions
      uint8_t ap : 2;
      /// @brief See Table D8-95 Stage 1 Shareability attributes. Only applies
      /// to normal cacheable memory. Set to 0 for default behaviour (non-shared).
      uint8_t sh : 2 = 0;
      /// @brief Can be hardware managed, however SW should set this to 1
      /// otherwise a TLB fault is generated for this entry
      uint8_t access_flag : 1 = 1;
      /// @brief When 0, this entry is loaded into the TLB for all ASIDs
      uint8_t non_global : 1 = 0;
      /// @brief Page number of physical address (output address) of translation
      uint64_t phys_addr : 38;
      uint8_t guarded_page : 1 = 0;
      uint8_t dirty_bit_mod : 1 = 0;
      /// @brief Leave this field as 0
      uint8_t contiguous : 1 = 0;
      /// @brief Hierarchical Privileged eXecute Never bit
      uint8_t pxn_table : 1 = 0;
      /// @brief Hierarchical Unprivileged eXecute Never bit
      uint8_t uxn_table : 1 = 0;
      uint16_t ignored3 : 9 = 0;
   };
   static_assert(sizeof(PageDescriptor) == 8, "TableDescriptor must be 64-bits!");

   constexpr TableDescriptor UnifyDescriptors(
         TableDescriptor td,
         PageDescriptor pd = PageDescriptor{
               .valid = 1, .attr_index = 1, .ap = 00, .phys_addr = 0, .pxn_table = 1}) {
      union U1 {
         TableDescriptor td;
         uint64_t value;
      };
      union U2 {
         PageDescriptor pd;
         uint64_t value;
      };
      U1 u1{.td{td}};
      U2 u2{.pd{pd}};
      U1 r{.value = u1.value | u2.value};
      return r.td;
   }

} // namespace platform::mmu