#pragma once

#include <stdint.h>

namespace tar {

   constexpr char TMAGIC[6] = "ustar";

   // https://www.gnu.org/software/tar/manual/html_node/Standard.html
   struct PosixHeader final {   /* byte offset */
      char name[100];     /*   0 */
      char mode[8];       /* 100 */
      char uid[8];        /* 108 */
      char gid[8];        /* 116 */
      char size[12];      /* 124 */
      char mtime[12];     /* 136 */
      char chksum[8];     /* 148 */
      char typeflag;      /* 156 */
      char linkname[100]; /* 157 */
      char magic[6];      /* 257 */
      char version[2];    /* 263 */
      char uname[32];     /* 265 */
      char gname[32];     /* 297 */
      char devmajor[8];   /* 329 */
      char devminor[8];   /* 337 */
      char prefix[155];   /* 345 */
                          /* 500 */
      char padding[12] ;
   };
   static_assert(sizeof(PosixHeader) == 512, "Tar header invalid.");

   /// @brief Encapsulates a single file in the tarball
   struct File final {
      /// @brief Pointer to the header of the file
      PosixHeader const* header;
      /// @brief The (parser) size of the file (in bytes)
      uint64_t size;
      /// @brief The pointer to the file's contents
      void* file;
      /// @brief Pointer to the end of this tar block
      uint8_t* end;
      // Validate the current file
      bool is_valid() const;
   };

   /**
    * @brief
    * Parser to step through the tar files one-by-one.
    */
   class Parser final {
   public:
      /// @brief Iterator class to iterate through the tarball
      struct iterator {
         // Dereference the current file in iteration
         File const& operator*() const { return cur_file_; }
         // Move to the next file in the tarball. Sets ptr_ to nullptr when
         // we're past the last file.
         iterator& operator++();
         // Two iterators are equal IFF the pointers are equal
         bool operator!=(const iterator& a) const { return a.ptr_ != ptr_; };

      private:
         friend class Parser;
         // Build iterator to tarball, use nullptr to indicate end interator
         iterator(uint8_t* file) : ptr_{file}, cur_file_{} { populate_cur_file(); };
         // Populate the cur_file_ field at the pointer
         void populate_cur_file();
         // Pointer to the header of the current file we're parsing
         uint8_t* ptr_;
         // Cached tar::File metadata
         File cur_file_;
      };

   public:
      Parser(void* file) : file_{file} {}
      iterator begin() const { return iterator{reinterpret_cast<uint8_t*>(file_)}; }
      iterator end() const { return iterator{nullptr}; }

   private:
      void* file_;
   };

} // namespace tar
