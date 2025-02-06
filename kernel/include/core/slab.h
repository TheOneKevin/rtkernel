#pragma once

#include <libkernel/status.h>
#include <stddef.h>

namespace core::slab {

   /**
    * @brief
    * Extra bootstrapping code to initialize the slab allocator.
    */
   void init();

   /**
    * @brief Allocate an object of an arbitrary size.
    *
    * @param size The size of the object
    * @return Result<void*> Non-null pointer to the allocated object
    */
   Result<void*> alloc(size_t size, size_t alignment);

   /**
    * @brief Allocate a buffer for type T
    *
    * @tparam T Type to allocate buffer for
    * @return Result<void*> Wrapper pointer to allocated buffer
    */
   template <typename T>
   Result<void*> alloc() {
      return alloc(sizeof(T), alignof(T));
   }

   /**
    * @brief Free an object. The pointer must be exactly that returned by
    * an alloc() function, otherwise nothing will happen. If a nullptr is
    * passed, nothing will happen.
    *
    * @param obj Object to free
    */
   void free(void* obj);

} // namespace core::slab
