#include <cxx/utility.h>
#include <string.h>
#include <unistd.h>

#include <cerrno>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <unordered_map>

#include "platform/platform.h"
#include "user/print.h"
#include "user/private/_IO_FILE.h"
#include "user/services.h"

#define restrict __restrict

using rpc_wrapper::io::TxPacket;

extern "C" {

//===----------------------------------------------------------------------===//
// Our own private ABI
//===----------------------------------------------------------------------===//

WEAK void __crt0_init_hook() {
   // Wait for the devices to come in
   user::services::who_is("/dev/ttyS0");
   // Open the device S0
   stdout = fopen("/dev/ttyS0", "rw");
   stdin = stdout;
   stderr = stdout;
   if (errno != 0) {
      exit(errno);
   }
}

WEAK void putchar_log_(char c) {
   using namespace platform;
#ifdef ENABLE_UART3_DEBUG
   while (PeripheralMemoryMap.UART3.FR->tx_fifo_full);
   PeripheralMemoryMap.UART3.DR->data = static_cast<uint8_t>(c);
#else
   while (PeripheralMemoryMap.UART0.FR->tx_fifo_full);
   PeripheralMemoryMap.UART0.DR->data = static_cast<uint8_t>(c);
#endif
}

//===----------------------------------------------------------------------===//
// unistd.h
//===----------------------------------------------------------------------===//

int chdir(const char*) {
   errno = ENOENT;
   return -1;
}

char* getcwd(char* buf, size_t size) {
   if (buf == NULL || size == 0) {
      errno = EINVAL;
      return NULL;
   }
   strncpy(buf, "/", size);
   return buf;
}

long pathconf(const char*, int name) {
   if (name == _PC_PATH_MAX) {
      return PATH_MAX;
   } else {
      errno = EINVAL;
      return -1;
   }
}

//===----------------------------------------------------------------------===//
// stdio.h
//===----------------------------------------------------------------------===//

char* realpath(const char* file_name, char* resolved_name) {
   errno = EINVAL;
   return NULL;
}

char* getenv(const char* name) {
   auto var = user::internal::environ_.find(name);
   if (var != user::internal::environ_.end()) {
      return const_cast<char*>(var->second.c_str());
   }
   return NULL;
   /*
   if(!std::strcmp(name, "LIBUNWIND_PRINT_APIS")) return env;
   if(!std::strcmp(name, "LIBUNWIND_PRINT_UNWINDING")) return env;
   if(!std::strcmp(name, "LIBUNWIND_PRINT_DWARF")) return env;
   */
}

FILE* fopen(const char* restrict filename, const char* restrict mode) {
   // Mode must be "rw"
   if (strcmp(mode, "rw")) {
      errno = EINVAL;
      return NULL;
   }
   // See if the file exists in the first place
   if (!user::services::name_exists(filename)) {
      errno = ENOENT;
      return NULL;
   }
   // Ask the nameserver to grab the file for us
   try {
      auto& client = user::services::who_is(filename);
      auto file = (FILE*)malloc(sizeof(FILE));
      if (file == NULL) {
         errno = ENOMEM;
         return NULL;
      }
      file->buffer = new TxPacket();
      file->buffer_ptr = 0;
      file->client = &client;
      return file;
   } catch (...) {
      errno = ENOENT;
      return NULL;
   }
}

int fclose(FILE* fp) {
   // Flush the file
   auto res = fflush(fp);
   if (res != 0) {
      return EOF;
   }
   // Delete the unique ptr
   delete fp->buffer;
   // Free the fp
   free(fp);
   return 0;
}

size_t fread(void* restrict ptr, size_t size, size_t nitems, FILE* restrict stream) {
   size_t i;
   char* c = (char*)ptr;
   for (i = 0; i < size * nitems; i++) {
      auto ch = fgetc(stream);
      if (ch == EOF) break;
      *c++ = ch;
   }
   return i;
}

void putchar_(char c) {
   fputc(c, stdout);
   const bool is_newline = c == '\r' || c == '\n';
   if (is_newline) fflush(stdout);
}

int fflush(FILE* fp) { return user::services::fflush(fp); }
int fputc(int c, FILE* fp) { return user::services::putc(fp, c); }
int fgetc(FILE* fp) { return user::services::getc(fp); }
int getchar(void) { return getc(stdin); }
int getc(FILE* fp) { return fgetc(fp); }
int putc(int c, FILE* fp) { return fputc(c, fp); }
int putchar(int c) { return putchar_(c), c; }

//===----------------------------------------------------------------------===//
// C/C++ ABI
//===----------------------------------------------------------------------===//

void _Exit(int ec) {
   if (ec != 0) {
      user::log("Exiting with error code %d\r\n", ec);
   }
   user::thread::exit();
}

void __assert_fail(const char* expr, const char* file, unsigned int line, const char* function) {
   /*
   user::print(
      "Assert failed at %s:%d\r\n"
      "              in \"%s\"\r\n"
      "              TID %lld\r\n",
      loc.file_name(), loc.line(), loc.function_name(), user::thread::get_tid());
   */
   printf("Assertion failed: %s (%s: %s: %u)\n", expr, file, function, line);
   abort();
}

} // extern "C"
