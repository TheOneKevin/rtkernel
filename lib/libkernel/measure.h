#pragma once

#include <cxx/utility.h>

namespace libkernel {

   // All the time counts in ms
   struct PACKED PerfStats {
      uint64_t min;
      uint64_t max;
      uint64_t total;
      uint64_t average;
   };

   class PerfMonitor {
   public:
      PerfStats stats;

   private:
      bool do_start;
      uint64_t start;
      uint64_t counter;

   public:
      PerfMonitor();
      void start_measure(std::source_location const& loc = std::source_location::current());
      void end_measure(std::source_location const& loc = std::source_location::current());
      void count() { stats.total++; }
      PerfStats& get_stats();
      void reset();
   };

   struct PerfSymbol {
      uint64_t name_addr;
      size_t size;
      uint64_t monitor_addr;
   };

} // namespace libkernel

#define DECLARE_KCOUNTERS(name, size)                                                            \
   const char __perfstrtab_##name[]                                                              \
         __attribute__((section("kcounters.strs"), used, retain, aligned(1))) = STRINGIFY(name); \
   SECTION("kcounters.ctrs") static libkernel::PerfMonitor name[size];                           \
   struct libkernel::PerfSymbol __perfsymbol_##name                                              \
         __attribute__((section("kcounters.idx"), used, retain, aligned(1))) {                   \
      (uint64_t)&__perfstrtab_##name, size, (uint64_t)&name                                      \
   };
