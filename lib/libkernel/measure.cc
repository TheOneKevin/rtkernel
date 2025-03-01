#include "measure.h"

#include <libkernel/assert.h>
#include <platform/arch.h>

namespace libkernel {

   PerfMonitor::PerfMonitor() : do_start{false}, start{0}, counter{0}, stats{0, 0, 0, 0} {}

   void PerfMonitor::start_measure(std::source_location const& loc) {
      assert(!do_start, "Already started the measurement", loc);
      do_start = true;
      start = platform::arch::read_arm_timer_ms();
   }

   void PerfMonitor::end_measure(std::source_location const& loc) {
      assert(do_start, "Measurement not started yet", loc);
      uint64_t end = platform::arch::read_arm_timer_ms();
      assert(end >= start, "End time is less than start time");
      uint64_t delta = end - start;

      do_start = false;
      counter += 1;
      stats.total += delta;
      if (stats.min == 0 || delta < stats.min) stats.min = delta;
      if (delta > stats.max) stats.max = delta;
      stats.average = stats.total / counter;
   }

   PerfStats& PerfMonitor::get_stats() { return stats; }

   void PerfMonitor::reset() {
      do_start = false;
      start = 0;
      counter = 0;
      stats = {0, 0, 0, 0};
   }

} // namespace libkernel
