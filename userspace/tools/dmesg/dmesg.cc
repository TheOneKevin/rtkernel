#include "rpc_wrapper/interface.h"
#include "user/services.h"
#include "user/thread.h"

void main() {
   auto& client = user::services::who_is("/var/log");
   uint64_t offset = 0;
   while (true) {
      // If there's no data, then let's wait
      auto pkt = client.invoke<rpc_wrapper::io::Read>(offset, 1, 0_us);
      if (pkt.size() == 0) {
         // Listen for user input now
         int c = user::services::getc(stdin, 1_us);
         if (c < 0) {
            // FIXME(kevin): The timeout for PTMX is actually not implemented
            user::services::delay(10_ticks);
         } else if (c == 0x3 /* ^C */) {
            user::thread::exit();
         }
      } else {
         offset = *((uint64_t*)pkt.data());
         auto* text = pkt.data() + 8;
         auto text_len = pkt.size() - 8;
         for (int i = 0; i < text_len; i++) {
            std::putc(text[i], stdout);
         }
         std::fflush(stdout);
         offset += text_len;
      }
   }
   std::fflush(stdout);
}
