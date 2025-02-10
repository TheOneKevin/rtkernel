#pragma once

#include <stddef.h>

#define mi_attr_malloc __attribute__((malloc))

extern "C" {

// ------------------------------------------------------
// Standard malloc interface
// ------------------------------------------------------

[[nodiscard]] void* mi_malloc(size_t size) noexcept mi_attr_malloc;
[[nodiscard]] void* mi_calloc(size_t count, size_t size) noexcept mi_attr_malloc;
[[nodiscard]] void* mi_realloc(void* p, size_t newsize) noexcept;
void* mi_expand(void* p, size_t newsize) noexcept;
void mi_free(void* p) noexcept;
[[nodiscard]] char* mi_strdup(const char* s) noexcept mi_attr_malloc;
[[nodiscard]] char* mi_strndup(const char* s, size_t n) noexcept mi_attr_malloc;
[[nodiscard]] char* mi_realpath(const char* fname, char* resolved_name) noexcept mi_attr_malloc;

// ------------------------------------------------------
// Extended functionality
// ------------------------------------------------------

#define MI_SMALL_WSIZE_MAX (128)
#define MI_SMALL_SIZE_MAX (MI_SMALL_WSIZE_MAX * sizeof(void*))

[[nodiscard]] void* mi_malloc_small(size_t size) noexcept mi_attr_malloc;
[[nodiscard]] void* mi_zalloc_small(size_t size) noexcept mi_attr_malloc;
[[nodiscard]] void* mi_zalloc(size_t size) noexcept mi_attr_malloc;
[[nodiscard]] void* mi_mallocn(size_t count, size_t size) noexcept mi_attr_malloc;
[[nodiscard]] void* mi_reallocn(void* p, size_t count, size_t size) noexcept;
[[nodiscard]] void* mi_reallocf(void* p, size_t newsize) noexcept;
[[nodiscard]] size_t mi_usable_size(const void* p) noexcept;
[[nodiscard]] size_t mi_good_size(size_t size) noexcept;

// ------------------------------------------------------
// Internals
// ------------------------------------------------------

[[nodiscard]] void* mi_new(size_t size) mi_attr_malloc;
[[nodiscard]] void* mi_new_aligned(size_t size, size_t alignment) mi_attr_malloc;
[[nodiscard]] void* mi_new_nothrow(size_t size) noexcept mi_attr_malloc;
[[nodiscard]] void* mi_new_aligned_nothrow(size_t size, size_t alignment) noexcept mi_attr_malloc;
[[nodiscard]] void* mi_new_n(size_t count, size_t size) mi_attr_malloc;

void mi_free_size(void* p, size_t size) noexcept;
void mi_free_size_aligned(void* p, size_t size, size_t alignment) noexcept;
void mi_free_aligned(void* p, size_t alignment) noexcept;
}

#undef mi_attr_malloc
