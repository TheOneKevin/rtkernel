#pragma once

#include <cxx/units.h>
#include <cxx/utility.h>
#include <stdint.h>

//===----------------------------------------------------------------------===//
// Kernel-level constants in core:: namespace
//===----------------------------------------------------------------------===//

namespace core {
   /// @brief Structure for a range of 64-bit addresses
   using Range = cxx::pair<uint64_t>;

   /// @brief Device pages for the kernel to map because I don't feel
   /// like adding large pages for them right away.
   constexpr uint64_t DevicePages[] = {
         // System timer
         0xfe00'3000,
         // UART0-3
         0xfe20'1000,
         // GICD
         0xff84'1000,
         // GICC
         0xff84'2000,
   };

   /// @brief Kernel offset, right now just put at the HI memory start
   constexpr auto KernelOffset = 0xffff'0000'0000'0000ULL;

   /// @brief Kernel image start address, should be kept in sync with the
   /// `linker.ld` description as well.
   constexpr auto KernelStart = 0xffff'8000'0000'0000ULL;

   /// @brief Userspace stack virtual address range
   constexpr Range UserStackRange{0x0000'fffe'8000'0000ULL, 0x0000'ffff'0000'0000ULL};

   /// @brief Userspace heap virtual address range
   constexpr Range UserHeapRange{0x0000'0000'1000'0000ULL, 0x0000'0000'e000'0000ULL};

   /// @brief Identity-mapped device memory range available in userspace
   constexpr Range UserDeviceRange{0x0000'0000'fe00'0000ULL, 0x0000'0000'ff85'0000ULL};

   /// @brief Userspace performance counters address base
   constexpr uint64_t UserPerfAddress = 0x0000'fffd'0000'0000ULL;

   /// @brief Userspace INITRD address base
   constexpr uint64_t UserInitrdAddress = 0x0000'fffe'0000'0000ULL;

   /// @brief Length of a kernel tick (in uS)
   constexpr auto KernelTickInterval = 10_ms;

   /// @brief Maximum number of priority levels for the threads
   constexpr int MaxPriorityNum = 32;

   /// @brief Maximum number of thread descriptors available
   constexpr int MaxThreadsNum = 64;

   /// @brief Maximum size of an IPC message
   constexpr auto MaxMessageLength = 256;

} // namespace core

//===----------------------------------------------------------------------===//
// Special kernel tick type
//===----------------------------------------------------------------------===//

struct tick_t {
   constexpr tick_t() : value{0} {}
   constexpr explicit tick_t(unsigned long long x) : value{x} {}
   constexpr explicit tick_t(us_t x) : value{x / core::KernelTickInterval} {}
   constexpr explicit operator uint64_t() const { return value; }
   constexpr explicit operator int64_t() const { return int64_t(value); }
   constexpr explicit operator us_t() const { return value * core::KernelTickInterval; }
   constexpr tick_t operator+(tick_t other) const { return tick_t{other.value + value}; }
   constexpr tick_t operator-(tick_t other) const { return tick_t{value - other.value}; }
   constexpr bool operator<(tick_t other) const { return value < other.value; }
   constexpr bool operator==(tick_t other) const { return value == other.value; }
   constexpr bool operator>=(tick_t other) const { return value >= other.value; }
#ifdef USERSPACE
   constexpr explicit operator double() const { return double(value); }
#endif

private:
   unsigned long long value;
};

constexpr tick_t operator"" _ticks(unsigned long long x) { return tick_t{x}; }

//===----------------------------------------------------------------------===//
// Declare these lists in the global namespace
//===----------------------------------------------------------------------===//

#define SYSCALL_LIST_MACRO(F) \
   F(THREAD_CREATE)           \
   F(THREAD_MY_TID)           \
   F(THREAD_MY_PARENT_TID)    \
   F(THREAD_YIELD)            \
   F(THREAD_EXIT)             \
   F(THREAD_SEND)             \
   F(THREAD_RECEIVE)          \
   F(THREAD_REPLY)            \
   F(AWAIT_EVENT)

DECLARE_ENUM(Syscall, SYSCALL_LIST_MACRO, uint16_t);
DECLARE_STRING_TABLE(Syscall, syscall_names, SYSCALL_LIST_MACRO);
#undef SYSCALL_LIST_MACRO

#define EVENT_LIST_MACRO(F) \
   F(UPDATE_TIME)           \
   F(UART0_CTS)             \
   F(UART0_RX)              \
   F(UART0_TX)              \
   F(UART3_CTS)             \
   F(UART3_RX)              \
   F(UART3_TX)              \
   F(KCOUNTER_MAP)          \
   F(KCOUNTER_LENGTH)       \
   F(KCOUNTER_OFFSET)       \
   F(SET_IDLE_THREAD)

DECLARE_ENUM(Event, EVENT_LIST_MACRO, uint32_t);
DECLARE_STRING_TABLE(Event, event_names, EVENT_LIST_MACRO);
#undef EVENT_LIST_MACRO
