#include <cxx/new.h>
#include <mimalloc/mimalloc.h>

// Basic delete operators

void operator delete(void* p) noexcept { mi_free(p); };
void operator delete[](void* p) noexcept { mi_free(p); };

// Non-throwing delete operators

void operator delete(void* p, const cxx::nothrow_t&) noexcept { mi_free(p); }
void operator delete[](void* p, const cxx::nothrow_t&) noexcept { mi_free(p); }

// Basic new operators

[[nodiscard]] void* operator new(size_t n) noexcept(false) { return mi_new(n); }
[[nodiscard]] void* operator new[](size_t n) noexcept(false) { return mi_new(n); }

// Non-throwing new operators

[[nodiscard]] void* operator new(size_t n, const cxx::nothrow_t& tag) noexcept {
   (void)(tag);
   return mi_new_nothrow(n);
}
[[nodiscard]] void* operator new[](size_t n, const cxx::nothrow_t& tag) noexcept {
   (void)(tag);
   return mi_new_nothrow(n);
}

//

void operator delete(void* p, size_t n) noexcept { mi_free_size(p, n); };
void operator delete[](void* p, size_t n) noexcept { mi_free_size(p, n); };

//

void operator delete(void* p, cxx::align_val_t al) noexcept {
   mi_free_aligned(p, static_cast<size_t>(al));
}
void operator delete[](void* p, cxx::align_val_t al) noexcept {
   mi_free_aligned(p, static_cast<size_t>(al));
}
void operator delete(void* p, size_t n, cxx::align_val_t al) noexcept {
   mi_free_size_aligned(p, n, static_cast<size_t>(al));
};
void operator delete[](void* p, size_t n, cxx::align_val_t al) noexcept {
   mi_free_size_aligned(p, n, static_cast<size_t>(al));
};
void operator delete(void* p, cxx::align_val_t al, const cxx::nothrow_t&) noexcept {
   mi_free_aligned(p, static_cast<size_t>(al));
}
void operator delete[](void* p, cxx::align_val_t al, const cxx::nothrow_t&) noexcept {
   mi_free_aligned(p, static_cast<size_t>(al));
}

//

void* operator new(size_t n, cxx::align_val_t al) noexcept(false) {
   return mi_new_aligned(n, static_cast<size_t>(al));
}
void* operator new[](size_t n, cxx::align_val_t al) noexcept(false) {
   return mi_new_aligned(n, static_cast<size_t>(al));
}
void* operator new(size_t n, cxx::align_val_t al, const cxx::nothrow_t&) noexcept {
   return mi_new_aligned_nothrow(n, static_cast<size_t>(al));
}
void* operator new[](size_t n, cxx::align_val_t al, const cxx::nothrow_t&) noexcept {
   return mi_new_aligned_nothrow(n, static_cast<size_t>(al));
}
