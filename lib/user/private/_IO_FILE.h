// IWYU pragma: private
#pragma once

#include <rpc_wrapper/interface.h>

#include "cxx/circular_fifo.h"
#include "user/rpc.h"

#if __INCLUDE_LEVEL__ > 1
#error "Do not include this (_IO_FILE.h) is any other header file."
#endif
#if !defined(USERSPACE_LIBRARY)
#error "Do not include this file. You don't know what you're doing."
#endif

/**
 * @brief 
 * This is the underlying definition of the opaque struct for FILE.
 * This stores which I/O server we should redirect our read/writes to,
 * along with any I/O buffers involved.
 */
struct _IO_FILE {
   using RingBufferT = cxx::CircularFifo<256, char>;

   /// @brief Pointer to the allocated transmit buffer
   rpc_wrapper::io::TxPacket* buffer;
   // FIXME(kevin): Do we need both buffer and rx_buffer?
   /// @brief Buffer to received message.
   RingBufferT* rx_buffer;
   /// @brief Current place in the buffer
   size_t buffer_ptr;
   /// @brief The underlying RPC client to send TX packets to
   user::rpc::client* client;
   /// @brief The channel of the FD in the client
   int channel;
   /// @brief Buffer type, defined by _IO(F/L/N)BF
   int buffer_type;
};
