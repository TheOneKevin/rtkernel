#include <cstdlib>

#include "initd.h"
#include "rpc_wrapper/interface.h"
#include "user/rpc.h"

#ifdef BLOCKING_LOG
#include "platform/platform.h"
#endif

using namespace user;

constexpr int VarLogBufferSize = 8_KiB;
static RxPacket rx_packet{};
static char* var_log_buffer;
static int64_t buf_ptr;

void init_varlog() {
   var_log_buffer = (char*)calloc(VarLogBufferSize + 1, 1);
   buf_ptr = 0;
}

void putc_varlog(char c) {
   var_log_buffer[(buf_ptr++) % VarLogBufferSize] = c;
#ifdef BLOCKING_LOG
   using namespace platform;
   while (PeripheralMemoryMap.UART0.FR->tx_fifo_full);
   PeripheralMemoryMap.UART0.DR->data = static_cast<uint8_t>(c);
#endif
}

void Defer_Read_VarLog(uint64_t offset) {
   const auto caller = rpc::server().sender_tid();
   rx_packet.resize(0);
   // If there's no data, return zero and don't block
   if (offset >= buf_ptr) {
      rpc::defer_reply<rpc_wrapper::io::Read>(caller, rx_packet);
      return;
   }
   // Grab the logging window start location
   uint64_t start = std::max(buf_ptr - VarLogBufferSize, 0L);
   // Check if the offset is below the window, meaning the data is overwritten
   // If so, set the offset to the start position
   offset = std::max(start, offset);
   // Now start counting from the offset
   rx_packet.append(&offset, sizeof(offset));
   auto i = offset;
   while (!rx_packet.full() && i < buf_ptr) {
      rx_packet.append(var_log_buffer[(i++) % VarLogBufferSize]);
   }
   rpc::defer_reply<rpc_wrapper::io::Read>(caller, rx_packet);
}

void Write_VarLog(TxPacket pkt) {
   for (unsigned i = 0; i < pkt.size(); i++) {
      putc_varlog(pkt.data()[i]);
   }
}
