#pragma once
#include <stdint.h>

#define u64 uint64_t

enum class us_t : u64 {};

constexpr us_t operator*(unsigned long long x, us_t y) { return us_t{x * u64(y)}; }
constexpr us_t operator+(us_t x, us_t y) { return us_t{u64(x) + u64(y)}; }
constexpr us_t operator-(us_t x, us_t y) { return us_t{u64(x) - u64(y)}; }
constexpr us_t operator%(us_t x, us_t y) { return us_t{u64(x) % u64(y)}; }
constexpr us_t operator+=(us_t& x, us_t y) { return x = x + y; }
constexpr u64 operator/(us_t x, us_t y) { return u64(x) / u64(y); }

/**
 * @brief Denote that the literal should be in microseconds (us)
 */
constexpr us_t operator"" _us(unsigned long long x) { return us_t{x}; }

/**
 * @brief Convert mili-seconds -> us (1 ms = 1000 us)
 */
constexpr us_t operator"" _ms(unsigned long long x) { return x * 1000_us; }

/**
 * @brief Convert seconds -> us (1 second = 1000 ms)
 */
constexpr us_t operator"" _s(unsigned long long x) { return x * 1000_ms; }

/**
 * @brief Convert minutes -> us (1 minute = 60 seconds)
 */
constexpr us_t operator"" _min(unsigned long long x) { return x * 60_s; }

/**
 * @brief Convert kibibytes -> bytes (1 KiB = 1024 bytes)
 */
constexpr u64 operator"" _KiB(unsigned long long x) { return x * 1024ULL; }

/**
 * @brief Convert mebibytes -> bytes (1 MiB = 1024 KiB)
 */
constexpr u64 operator"" _MiB(unsigned long long x) { return x * 1024_KiB; }

/**
 * @brief Convert gibibytes -> bytes (1 GiB = 1024 MiB)
 */
constexpr u64 operator"" _GiB(unsigned long long x) { return x * 1024_MiB; }

#undef u64
