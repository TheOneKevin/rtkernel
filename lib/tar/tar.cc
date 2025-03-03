#include "tar/tar.h"

#include <cxx/utility.h>

static unsigned parse_octal(char const* octal_size) {
   unsigned size = 0;
   for (int i = 0; i < 11; i++) size = size * 8 + (octal_size[i] - '0');
   return size;
}

void tar::Parser::iterator::populate_cur_file() {
   if (ptr_ == nullptr) return;
   auto header = reinterpret_cast<PosixHeader const*>(ptr_);
   cur_file_.header = header;
   cur_file_.size = parse_octal(header->size);
   cur_file_.file = ptr_ + sizeof(PosixHeader);
   cur_file_.end = ptr_ + cxx::align_up(cur_file_.size + sizeof(PosixHeader), 512UL);
}

tar::Parser::iterator& tar::Parser::iterator::operator++() {
   ptr_ += cxx::align_up(cur_file_.size + sizeof(PosixHeader), 512UL);
   // The end block is 2x 512b blocks  of all zeroes
   bool is_all_zero = true;
   for (int i = 0; i < 512 * 2; i++)
      if (ptr_[i] != 0) is_all_zero = false;
   // And if this is the end block, then set ptr_ to nullptr
   if (is_all_zero) {
      ptr_ = nullptr;
   } else {
      populate_cur_file();
   }
   return *this;
}

bool tar::File::is_valid() const { return false; }
