#pragma once

#include <user/rpc.h>
#include <user/syscalls.h>

#include <array>
#include <unordered_map>

#include <rpc_wrapper/interface.h>

using rpc_wrapper::io::_::Config;

namespace io {

   extern std::unordered_map<tid_t, Config> configs;

   void server_main(Config config);
   void notifier_main(Config config);

} // namespace io

template <size_t M, size_t PacketSize>
class PacketRingBuffer {
   using Packet = user::rpc::MessageBuffer<PacketSize>;

public:
   PacketRingBuffer() = default;
   /// @brief Check if buffer is empty
   bool empty() const { return count == 0; }
   /// @brief Current number of packets in the buffer
   size_t size() const { return count; }
   /// @brief Return true if there are no more entries in the buffer
   bool is_full() const { return count == M; }
   /// @brief Checks if `packet` can fit into the ring buffer
   bool can_fit(const Packet& packet) {
      if (empty()) return true;
      if (count < M) return true;
      // If buffer is full, check if we can append to the current packet at head
      size_t available = buffer[head].capacity() - buffer[head].size();
      return available >= packet.size();
   }
   /// @brief Push `packet`'s data into the ring buffer
   void push(Packet& packet) {
      // Nothing to add
      if (packet.size() == 0) return;
      // Special case: `buffer` is empty
      if (empty()) {
         buffer[head] = packet;
         count = 1;
         return;
      }

      // Try to append the current packet at head if there's space
      auto current_size = buffer[head].size();
      auto available = buffer[head].capacity() - current_size;
      if (packet.size() <= available) {
         // The entire packet fits into the current slot
         buffer[head].append(packet.data(), packet.size());
         return;
      }

      // The packet doesn't fit entirely in the current slot
      // First, fill the current slot as much as possible
      if (available > 0) {
         buffer[head].append(packet.data(), available);

         // Prepare the remaining data for the next slot
         Packet remaining;
         remaining.append(packet.data() + available, packet.size() - available);
         packet = remaining;
      }

      // Move to the next slot
      head = (head + 1) % M;

      // If buffer is full, overwrite the oldest packet
      if (count == M) {
         tail = (tail + 1) % M;
      } else {
         count++;
      }

      // Place the remaining data in the new slot
      buffer[head] = packet;
      full = (head == tail);
   }
   /// @brief Pop a packet from the buffer, will not return it.
   void pop() {
      if (empty()) {
         throw std::runtime_error("Cannot pop from an empty buffer");
      }
      buffer[tail].resize(0);
      if (!(count == 1 && head == tail)) {
         tail = (tail + 1) % M;
      }
      count--;
      full = false;
   }
   /// @brief Peek at the next packet without removing it
   const Packet& peek() const {
      if (empty()) {
         throw std::runtime_error("Cannot pop from an empty buffer");
      }
      return buffer[tail];
   }

private:
   std::array<Packet, M> buffer;
   size_t head = 0;
   size_t tail = 0;
   size_t count = 0;
   bool full = false;
};
