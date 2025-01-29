#pragma once
#include <stdint.h>

/**
 * @brief Convert mili-seconds -> us (1 ms = 1000 us)
 */
constexpr uint64_t operator"" _ms(unsigned long long x) { return x * 1000ULL; }

/**
 * @brief Convert seconds -> us (1 second = 1000 ms)
 */
constexpr uint64_t operator"" _s(unsigned long long x) { return x * 1000_ms; }

/**
 * @brief Convert minutes -> us (1 minute = 60 seconds)
 */
constexpr uint64_t operator"" _min(unsigned long long x) { return x * 60_s; }

/**
 * @brief Convert kibibytes -> bytes (1 KiB = 1024 bytes)
 */
constexpr uint64_t operator"" _KiB(unsigned long long x) { return x * 1024ULL; }

/**
 * @brief Convert mebibytes -> bytes (1 MiB = 1024 KiB)
 */
constexpr uint64_t operator"" _MiB(unsigned long long x) { return x * 1024_KiB; }

/**
 * @brief Convert gibibytes -> bytes (1 GiB = 1024 MiB)
 */
constexpr uint64_t operator"" _GiB(unsigned long long x) { return x * 1024_MiB; }
