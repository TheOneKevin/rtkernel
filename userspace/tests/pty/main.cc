#include <user/services.h>
using namespace user;

void main() {
   int fd = services::posix_openpt(0);
   auto name = services::ptsname(fd);
   std::printf("%s\r\n", name.c_str());
}
