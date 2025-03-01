#pragma once

#include <stddef.h>
#include <stdint.h>

namespace cxx {

   template <int N, typename T>
   struct CircularFifo final {
   public:
      /// @brief Add an element to the FIFO
      void push(T value) {
         // 1. Do nothing if the FIFO is full
         if (full()) return;
         // 2. Insert item at tail end of queue
         buffer_[tail_] = value;
         // 3. Increment the tail pointer
         tail_ = (tail_ + 1) % N;
         count_++;
      }

      /// @brief Remove and return the next element from the FIFO
      T pop() {
         // 1. Skip popping if empty
         if (empty()) return 0;
         // 2. Pop item from the head
         T value = buffer_[head_];
         // 3. Move the head pointer
         head_ = (head_ + 1) % N;
         count_--;
         return value;
      }

      /// @brief Check if FIFO is empty
      bool empty() const { return count_ == 0; }
      /// @brief Check if FIFO is full
      bool full() const { return count_ == N; }
      /// @brief Get current number of elements
      size_t size() const { return count_; }
      /// @brief Get maximum capacity
      constexpr auto capacity() const { return N; }

      /// @brief Clear the queue
      void clear() {
         count_ = 0;
         head_ = 0;
         tail_ = 0;
      }

      CircularFifo() : head_{0}, tail_{0}, count_{0} {}

   private:
      T buffer_[N];
      /// @brief Points to next write position
      int head_;
      /// @brief Points to next read position
      int tail_;
      /// @brief Current number of elements
      int count_;
   };

} // namespace cxx