#pragma once
#include <cxx/utility.h>
#include <stddef.h>

namespace cxx {

   template <typename T, size_t N>
   class array {
   public:
      using value_type = T;
      using size_type = size_t;
      using reference = T&;
      using const_reference = const T&;
      using iterator = T*;
      using const_iterator = const T*;

   private:
      T data_[N];

   public:
      template <typename... Ts>
         requires(sizeof...(Ts) == N)
      constexpr array(Ts&&... init) : data_{cxx::forward<Ts>(init)...} {}
      constexpr reference operator[](size_type index) { return data_[index]; }
      constexpr const_reference operator[](size_type index) const { return data_[index]; }
      constexpr size_type size() const noexcept { return N; }
      constexpr bool empty() const noexcept { return N == 0; }
      constexpr const_iterator begin() const noexcept { return data_; }
      constexpr const_iterator end() const noexcept { return data_ + N; }
      constexpr const T* data() const noexcept { return data_; }
   };

   template <typename T, typename... Args>
   array(T, Args...) -> array<T, 1+sizeof...(Args)>;

} // namespace cxx
