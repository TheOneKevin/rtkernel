#include <cxx/string.h>
#include <stdint.h>

#include "loader.h"

using cxx::strcmp;
using cxx::strlen;

// FDT header structure
struct fdt_header {
   uint32_t magic;
   uint32_t totalsize;
   uint32_t off_dt_struct;
   uint32_t off_dt_strings;
   uint32_t off_mem_rsvmap;
   uint32_t version;
   uint32_t last_comp_version;
   uint32_t boot_cpuid_phys;
   uint32_t size_dt_strings;
   uint32_t size_dt_struct;
};

// FDT values
#define FDT_MAGIC 0xd00dfeed
#define FDT_BEGIN_NODE 0x1
#define FDT_END_NODE 0x2
#define FDT_PROP 0x3
#define FDT_NOP 0x4
#define FDT_END 0x9

// Helper function to convert big-endian to CPU endianness
static uint32_t be32_to_cpu(uint32_t value) {
   uint8_t *bytes = (uint8_t *)&value;
   return ((uint32_t)bytes[0] << 24) | ((uint32_t)bytes[1] << 16) | ((uint32_t)bytes[2] << 8) |
          (uint32_t)bytes[3];
}

const char *loader::get_dtb_bootargs(void *dtb) {
   struct fdt_header *header = (struct fdt_header *)dtb;

   // Verify DTB magic number
   if (be32_to_cpu(header->magic) != FDT_MAGIC) {
      return nullptr;
   }

   // Get offsets in CPU endianness
   uint32_t struct_offset = be32_to_cpu(header->off_dt_struct);
   uint32_t strings_offset = be32_to_cpu(header->off_dt_strings);

   // Navigate through the structure
   uint32_t *ptr = (uint32_t *)((uint8_t *)dtb + struct_offset);

   while (be32_to_cpu(*ptr) != FDT_END) {
      uint32_t token = be32_to_cpu(*ptr);
      ptr++;

      switch (token) {
         case FDT_BEGIN_NODE:
            // Skip node name (including padding)
            ptr = (uint32_t *)(((uintptr_t)ptr + strlen((char *)ptr) + 4) & ~3);
            break;

         case FDT_PROP: {
            uint32_t len = be32_to_cpu(*ptr);
            ptr++;
            uint32_t nameoff = be32_to_cpu(*ptr);
            ptr++;

            // Get property name from strings block
            const char *name = (const char *)dtb + strings_offset + nameoff;

            // Check if this is the bootargs property
            if (strcmp(name, "bootargs") == 0) {
               return (const char *)ptr;
            }

            // Skip property value (including padding)
            ptr = (uint32_t *)(((uintptr_t)ptr + len + 3) & ~3);
            break;
         }

         case FDT_END_NODE:
            break;

         case FDT_NOP:
            break;

         default:
            return nullptr;
      }
   }

   // bootargs not found
   return nullptr;
}
