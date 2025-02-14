#pragma once

#include <cxx/__internal/cstring.h>
#include <cxx/string_view.h>

namespace cxx {

   class string {
   private:
      char* data_;

   public:
      string(cxx::string_view str) {
         data_ = new char[str.size() + 1];
         cxx::memcpy(data_, str.data(), str.size());
         data_[str.size()] = 0;
      }
      auto const* c_str() const { return data_; }
      ~string() { delete[] data_; }
   };

} // namespace cxx
