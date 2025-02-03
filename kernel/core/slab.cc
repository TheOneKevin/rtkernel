#include "core/slab.h"

Result<void*> core::slab::alloc(unsigned int size) {
   (void) size;
   return E::INVALID;
}
