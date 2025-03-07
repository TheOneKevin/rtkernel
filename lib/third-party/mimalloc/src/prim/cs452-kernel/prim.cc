// clang-format off
#include <stddef.h>
#include <stdint.h>
#include <cxx/units.h>
#include <user/print.h>
#include <cxx/utility.h>

#include "cxx/utility.h"
#include "mimalloc.h"
#include "mimalloc/internal.h"
#include "platform/platform.h"
#include "mimalloc/prim.h"
// clang-format on

extern uint64_t __program_segment_end;

#ifndef ENOSYS
#define ENOSYS 38
#endif

void _mi_prim_mem_init(mi_os_mem_config_t* config) {
   config->page_size = 4_KiB;
   config->large_page_size = 0;
   config->alloc_granularity = 4_KiB;
   config->virtual_address_bits = 48;
   config->physical_memory = 2_GiB;
   config->has_overcommit = false;
   config->has_partial_free = false;
   config->has_virtual_reserve = false;
}

// Heap cannot be shrunk
int _mi_prim_free(void* addr, size_t size) {
   MI_UNUSED(addr);
   MI_UNUSED(size);
   return 0;
}

int _mi_prim_alloc(void* hint_addr, size_t size, size_t try_alignment, bool commit,
                   bool allow_large, bool* is_large, bool* is_zero, void** addr) {
   // Set defaults for features we don't support
   MI_UNUSED(hint_addr);
   MI_UNUSED(try_alignment);
   MI_UNUSED(commit);
   MI_UNUSED(allow_large);
   *is_large = false;
   *is_zero = false;
   // Increase the program break location
   // FIXME(kevin): We can accomodate the alignment too
   auto old_brk = __program_segment_end;
   __program_segment_end += size;
#ifdef MIMALLOC_LOG_BRK
   user::log("BRK moved %llX -> %llX, Commit? = %d\r\n", old_brk, __program_segment_end, commit);
#endif
   *addr = reinterpret_cast<void*>(old_brk);
   return 0;
}

int _mi_prim_commit(void* addr, size_t size, bool* is_zero) {
#ifdef MIMALLOC_LOG_BRK
   user::log("COMMIT %llX, SIZE %lld\r\n", addr, size);
#endif
   auto addr_val = reinterpret_cast<uint64_t>(addr);
   auto addr_start = cxx::align_down(addr_val, 4_KiB);
   auto addr_end = cxx::align_up(addr_val + size, 4_KiB);
   for (auto i = addr_start; i < addr_end; i += 4_KiB) {
      // auto ptr = reinterpret_cast<volatile uint64_t*>(i);
      // *ptr;
   }
   *is_zero = false;
   return 0;
}

int _mi_prim_decommit(void* addr, size_t size, bool* needs_recommit) {
   MI_UNUSED(addr);
   MI_UNUSED(size);
   *needs_recommit = false;
   return 0;
}

int _mi_prim_reset(void* addr, size_t size) {
   MI_UNUSED(addr);
   MI_UNUSED(size);
   return 0;
}

int _mi_prim_protect(void* addr, size_t size, bool protect) {
   MI_UNUSED(addr);
   MI_UNUSED(size);
   MI_UNUSED(protect);
   return 0;
}

int _mi_prim_alloc_huge_os_pages(void* hint_addr, size_t size, int numa_node, bool* is_zero,
                                 void** addr) {
   MI_UNUSED(hint_addr);
   MI_UNUSED(size);
   MI_UNUSED(numa_node);
   *is_zero = true;
   *addr = NULL;
   return ENOSYS;
}

size_t _mi_prim_numa_node(void) { return 0; }

size_t _mi_prim_numa_node_count(void) { return 1; }

mi_msecs_t _mi_prim_clock_now(void) {
   uint64_t res = platform::PeripheralMemoryMap.SysTimer.CHI.val();
   res = (res << 32) | platform::PeripheralMemoryMap.SysTimer.CLO.val();
   return res;
}

void _mi_prim_process_info(mi_process_info_t* pinfo) { MI_UNUSED(pinfo); }

void _mi_prim_out_stderr(const char* msg) { user::print(msg); }

bool _mi_prim_getenv(const char* name, char* result, size_t result_size) {
   MI_UNUSED(name);
   MI_UNUSED(result);
   MI_UNUSED(result_size);
   return false;
}

// We don't have randomness, so we can return false here
bool _mi_prim_random_buf(void* buf, size_t buf_len) {
   MI_UNUSED(buf);
   MI_UNUSED(buf_len);
   return false;
}

// We don't support multiple threads in 1 task, so these are blank

void _mi_prim_thread_init_auto_done(void) {}

void _mi_prim_thread_done_auto_done(void) {}

void _mi_prim_thread_associate_default_heap(mi_heap_t* heap) { MI_UNUSED(heap); }
