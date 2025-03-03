#include <cxx/new.h>
#include <mimalloc/mimalloc.h>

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
