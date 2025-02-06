#include <user/print.h>

namespace user::internal {
   char stream_buffer[PrintBufferSize];
   char* out_buf_ptr = stream_buffer;
} // namespace user::internal
