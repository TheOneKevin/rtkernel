#include <libkernel/assert.h>

void assert(bool condition, std::source_location const& loc) {
   // FIXME(kevin): Implement
}

void assert(bool condition, const char* message, std::source_location const& loc) {
   // FIXME(kevin): Implement
}

void panic(const char* message, std::source_location const& loc) {
   // FIXME(kevin): Implement
}
