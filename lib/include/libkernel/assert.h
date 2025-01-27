#pragma once

#include <cxx/source_location.h>
#include <cxx/util.h>

void assert(bool condition, std::source_location const& l = std::source_location::current());
void assert(bool condition,
            const char* message,
            std::source_location const& l = std::source_location::current());
void NORETURN panic(const char* message,
                    std::source_location const& l = std::source_location::current());
