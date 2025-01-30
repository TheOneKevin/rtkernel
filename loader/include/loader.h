#pragma once

#include <stdint.h>

extern "C" uint8_t loader_begin_;
extern "C" uint8_t loader_end_;

void bootstrap_pmm(uintptr_t initrd_end);
uint64_t bootstrap_paging();
uint64_t alloc_page_phys();
void map(uint64_t va, uint64_t pa);
