#include <cxx/string.h>
#include <cxx/utility.h>
#include <stdarg.h>
#include <stdint.h>

namespace cxx {

   namespace internal {
      struct PACKED FormatArgs {
         /// @brief Base of number to print
         unsigned base : 8 = 0;
         /// @brief Is signed?
         bool is_signed : 1 = 0;
         /// @brief Pad with zeros instead of spaces
         bool zeropad : 1 = 0;
         /// @brief Force plus sign
         bool fplus : 1 = 0;
         /// @brief Show space instead of '+'
         bool splus : 1 = 0;
         /// @brief Prefix 0x and 0
         bool prefix : 1 = 0;
         /// @brief Upper case for hex print
         bool small : 1 = 0;
         /// @brief Left-justify within field width
         bool left : 1 = 0;
         /// @brief Extra bit to pad this section off to 8-bits
         uint8_t reserved : 1 = 0;
         /// @brief Precision
         uint16_t precision : 16 = 0;
         /// @brief Width
         int16_t width : 16 = 0;
         /// @brief Length specifier, i.e., `l` or `L` or`h`
         char length : 8 = 0;
      };

      // Prints a character to the buffer using the given function
      template <void (*g)(char, char**)>
      static inline int f(char c, char** buf) {
         g(c, buf);
         return 1;
      }

      // Prints a number to the buffer using the given function
      template <void (*g)(char, char**)>
      static constexpr int num(char** _buf, int64_t num, FormatArgs args) {
         // 22 digits of uint64_t in oct + terminator
         char str[23];
         memset(str, 0, 23);
         int written = 0;
         char sign = 0;
         const bool negative = num < 0;
         // w is the effective width of what we're going to write
         int w = 0;
         // Base conversion into our str
         {
            const char* const base_str = args.small ? "0123456789abcdef" : "0123456789ABCDEF";
            auto divide = (unsigned long long)num;
            if (negative && args.is_signed) divide = -num;
            for (int i = 0; divide > 0; i++) {
               str[i] = base_str[divide % args.base];
               divide /= args.base;
            }
            if (num == 0) str[0] = '0';
         }
         // Pre-calculate the "w" value based on prefices
         if (args.prefix && args.base == 16) w += 2;
         if (args.prefix && args.base == 8) w++;
         if (args.is_signed && (negative || args.fplus || args.splus)) w++;
         w += strlen(str);
         w = cxx::max((int)args.width - w, 0);
         // Deal with signage
         sign = negative && args.is_signed ? '-' : sign;
         sign = !negative && args.fplus ? '+' : sign;
         sign = !negative && args.splus ? ' ' : sign;
         // Deal with non-zero right padding
         while (!args.zeropad && !args.left && (w-- > 0)) written += f<g>(' ', _buf);
         // Sign and prefixes go before the zero padding and after the space padding
         written = sign != 0 ? written + f<g>(sign, _buf) : written;
         if (args.prefix && (args.base == 16)) {
            written += f<g>('0', _buf);
            written += args.small ? f<g>('x', _buf) : f<g>('X', _buf);
         } else if (args.prefix && (args.base == 8)) {
            written += f<g>('0', _buf);
         }
         // Zero padding
         for (int p = args.precision; p > 0; p--) written += f<g>('0', _buf);
         while (args.zeropad && (w-- > 0)) written += f<g>('0', _buf);
         // Write the actual string
         for (int i = strlen(str); i > 0; i--) written += f<g>(str[i - 1], _buf);
         // Non-zero left padding
         while (!args.zeropad && args.left && (w-- > 0)) written += f<g>(' ', _buf);
         return written;
      }

      class FormatParserHelper {
      public:
         constexpr FormatParserHelper(const char* fmt) : fmt{fmt}, fmt_ptr{0} {}
         constexpr FormatArgs consume_flags() {
            FormatArgs args{};
            if (peek() != '%')
               return args;
            else
               getc();
            // 1. Collect the % flags first
            while (char c = peek()) {
               if (c == '0')
                  args.zeropad = 1;
               else if (c == ' ')
                  args.splus = 1;
               else if (c == '+')
                  args.fplus = 1;
               else if (c == '#')
                  args.prefix = 1;
               else if (c == '-')
                  args.left = 1;
               else
                  break;
               getc();
            }
            // 2. Parse the width
            if (is_digit(peek()))
               args.width = (int16_t)parse_num();
            else
               args.width = -1;
            // 3. Parse the precision
            args.precision = 0;
            if (peek() == '.') {
               getc();
               if (is_digit(peek())) args.precision = parse_num();
            }
            // 4a. Parse the length specifier
            if ((peek() == 'h') || (peek() == 'l') || (peek() == 'L')) args.length = getc();
            // 4b. Also ignore double 'l' specifier, i.e., %lld %llx, etc...
            if (peek() == 'l') getc();
            // 5. Parse the flags based on the type specifier
            switch (peek()) {
               case 'x':
                  args.small = 1;
                  [[fallthrough]];
               case 'X':
                  args.base = 16;
                  break;
               case 'o':
                  args.base = 8;
                  break;
               case 'u':
                  args.base = 10;
                  break;
               case 'p':
                  args.base = 16;
                  if (args.width == -1) {
                     args.width = 8;
                     args.zeropad = 1;
                  }
                  break;
               case 'i':
                  [[fallthrough]];
               case 'd':
                  args.base = 10;
                  args.is_signed = 1;
                  break;
               default:
                  break;
            }
            return args;
         }
         constexpr char peek() { return fmt[fmt_ptr]; }
         constexpr char getc() { return fmt[fmt_ptr++]; }

      private:
         constexpr int parse_num() {
            int num = 0;
            while (is_digit(peek())) num = num * 10 + (getc() - '0');
            return num;
         }
         constexpr bool is_digit(char c) { return (c) >= '0' && (c) <= '9'; }

      private:
         const char* const fmt;
         int fmt_ptr;
      };

   } // namespace internal

   template <void (*g)(char, char**)>
   static constexpr int vformat(char* buf, const char* fmt, va_list args) {
      using namespace cxx::internal;
      int written = 0;
      internal::FormatParserHelper parser{fmt};
      while (char c = parser.peek()) {
         // 1. No % specifier so just print the character verbatim
         if (c != '%') {
            written += f<g>(parser.getc(), &buf);
            continue;
         }
         // 2. Parse the % specifier and read from VARGS list
         const auto flags = parser.consume_flags();
         switch (parser.getc()) {
            case 's': {
               const auto* const str = va_arg(args, char const*);
               auto w = cxx::max((int)flags.width - (int)strlen(str), 0);
               while (!flags.left && (w-- > 0)) written += f<g>(' ', &buf);
               for (int i = 0; str[i] != '\0'; i++) written += f<g>(str[i], &buf);
               while (w-- > 0) written += f<g>(' ', &buf);
               break;
            }
            case 'c': {
               auto w = flags.width;
               while (!flags.left && (--w > 0)) written += f<g>(' ', &buf);
               written += f<g>((uint8_t)va_arg(args, int), &buf);
               while (--w > 0) written += f<g>(' ', &buf);
               break;
            }
            case 'x':
               [[fallthrough]];
            case 'X':
               [[fallthrough]];
            case 'o':
               [[fallthrough]];
            case 'i':
               [[fallthrough]];
            case 'd':
               [[fallthrough]];
            case 'u': {
               auto val = 0LL;
               if (flags.length == 'l')
                  val = va_arg(args, int64_t);
               else if (flags.length == 'h')
                  val = (int16_t)va_arg(args, int32_t);
               else
                  val = va_arg(args, int32_t);
               written += num<g>(&buf, val, flags);
               break;
            }
            case 'p': {
               written += num<g>(&buf, (uint64_t)va_arg(args, void*), flags);
               break;
            }
            case '%': {
               written += f<g>('%', &buf);
               break;
            }
            default:
               break;
         }
      }
      return written;
   }

   template <void (*g)(char, char**)>
   static constexpr int format(char* buf, const char* fmt, ...) {
      va_list args;
      va_start(args, fmt);
      int ret = -1;
      ret = cxx::vformat<g>(buf, fmt, args);
      va_end(args);
      return ret;
   }

} // namespace cxx