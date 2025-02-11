#pragma once

#define FENCE                            \
   do {                                  \
      __asm__ volatile("" ::: "memory"); \
   } while (0)
#define STRINGIFY_HIDDEN(x) #x
#define STRINGIFY(x) STRINGIFY_HIDDEN(x)
#define PACKED __attribute__((packed))
#define ALWAYS_INLINE __attribute__((always_inline))

#define DELETE_COPY_CTOR(T) T(const T&) = delete;
#define DELETE_COPY_ASSIGN(T) T& operator=(const T&) = delete;
#define DELETE_COPY(T) DELETE_COPY_CTOR(T) DELETE_COPY_ASSIGN(T)
#define DELETE_MOVE_CTOR(T) T(T&&) = delete;
#define DELETE_MOVE_ASSIGN(T) T& operator=(T&&) = delete;
#define DELETE_MOVE(T) DELETE_MOVE_CTOR(T) DELETE_MOVE_ASSIGN(T)
