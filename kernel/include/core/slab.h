#pragma once

#include <libkernel/status.h>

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
   Result<void*> alloc(unsigned int size);

   /**
    * @brief Free an object. The pointer must be exactly that returned by
    * an alloc() function, otherwise nothing will happen. If a nullptr is
    * passed, nothing will happen.
    *
    * @param obj Object to free
    */
   void free(void* obj);

} // namespace core::slab
