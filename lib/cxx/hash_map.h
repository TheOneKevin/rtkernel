#pragma once

#include <cxx/linked_list.h>
#include <cxx/new.h>
#include <cxx/string.h>
#include <stddef.h>
#include <user/print.h>

#include "cxx/concepts.h"

namespace cxx {

   //===-------------------------------------------------------------------===//
   // Concepts

   template <typename H, typename K>
   concept Hashable = requires(H h, K key) {
      { h(key) } -> convertible_to<size_t>;
   };

   template <typename T, typename V>
   concept Equatable = requires(T eq, V a, V b) {
      { eq(a, b) } -> convertible_to<bool>;
   };

   //===-------------------------------------------------------------------===//
   // Default hash function

   template <typename T>
   struct hash;

   // For integral types
   template <integral T>
   struct hash<T> {
      size_t operator()(T value) const noexcept { return static_cast<size_t>(value); }
   };

   // F pointer types (except C style string)
   template <typename T>
      requires(pointer<T> && !c_str<T>)
   struct hash<T> {
      size_t operator()(T ptr) const noexcept { return reinterpret_cast<size_t>(ptr); }
   };

   // For C style string (FNV-1a hash used by LLVM)
   template <typename T>
      requires(c_str<T>)
   struct hash<T> {
      size_t operator()(T str) const noexcept {
         size_t hash_basis = 14695981039346656037ULL;
         while (*str) {
            hash_basis ^= static_cast<unsigned char>(*str);
            hash_basis *= 1099511628211ULL;
            ++str;
         }
         return hash_basis;
      }
   };

   //===-------------------------------------------------------------------===//
   // Default euqal_to function

   template <typename T>
   struct equal_to;

   // For C style string
   template <typename T>
      requires(c_str<T>)
   struct equal_to<T> {
      bool operator()(T a, T b) const noexcept { return strcmp(a, b) == 0; }
   };

   // For others
   template <typename T>
      requires(!c_str<T> && equality_comparable<T>)
   struct equal_to<T> {
      bool operator()(const T &a, const T &b) const noexcept { return a == b; }
   };

   //===-------------------------------------------------------------------===//
   // Storage for HashMapNode

   template <typename T, size_t Strlen>
   struct Storage {
      using type = conditional_t<(c_str<T> && (Strlen > 0)), char[Strlen], T>;
   };

   //===-------------------------------------------------------------------===//
   // HashMapNode

   template <typename K, typename V, size_t Strlen>
      requires(((c_str<K> || c_str<V>) && Strlen > 0) || (!c_str<K> && !c_str<V>))
   struct HashMapNode final : public IntrusiveListNode<HashMapNode<K, V, Strlen>> {
      using KeyStorage = typename Storage<K, Strlen>::type;
      using ValueStorage = typename Storage<V, Strlen>::type;

      KeyStorage key;
      ValueStorage value;

      HashMapNode(const K &k, const V &v) : value{} {
         if constexpr (c_str<K> && (Strlen > 0))
            strncpy(key, k, Strlen);
         else
            key = k;
         if constexpr (c_str<V> && (Strlen > 0))
            strncpy(value, v, Strlen);
         else
            value = v;
      }
   };

   //===-------------------------------------------------------------------===//
   // HashMap

   template <typename K, typename V, size_t Strlen = 0, typename Hash = cxx::hash<K>,
             typename Equal = cxx::equal_to<K>,
             typename Allocator = cxx::Allocator<HashMapNode<K, V, Strlen>>,
             size_t BucketSize = 256>
      requires(Hashable<Hash, K> && Equatable<Equal, K> && valid_allocator<Allocator>)
   class HashMap final {
   public:
      using Node = HashMapNode<K, V, Strlen>;
      using List = IntrusiveList<Node>;

   private:
      Hash hash_func;
      Equal equal_func;
      Allocator alloc_func;
      List table[BucketSize];

   public:
      HashMap() = default;
      ~HashMap() {
         for (size_t i = 0; i < BucketSize; ++i) {
            while (!table[i].empty()) {
               Node *node = table[i].pop_front();
               node->~Node();
               alloc_func.deallocate(node, 1);
            }
         }
      }

      Node *insert(const K &key, const V &value) {
         size_t index = hash_func(key) % BucketSize;
         for (auto node : table[index]) {
            if (!equal_func(node->key, key)) continue;
            if constexpr (c_str<V> && (Strlen > 0)) {
               strncpy(node->value, value, Strlen);
            } else {
               node->value = value;
            }
            return node;
         }

         Node *new_node = alloc_func.allocate(1);
         new (new_node) Node(key, value);
         table[index].push_back(new_node);
         return new_node;
      }

      // FIXME(kevin): This hashmap really needs to be improved...
      /*const*/ Node *find(const K &key) const {
         size_t index = hash_func(key) % BucketSize;
         for (auto node : table[index]) {
            if (equal_func(node->key, key)) return node;
         }
         return nullptr;
      }

      Node *remove(const K &key) {
         size_t index = hash_func(key) % BucketSize;
         for (auto node : table[index]) {
            if (!equal_func(node->key, key)) continue;
            table[index].remove(node);
            return node;
         }
         return nullptr;
      }
   };

} // namespace cxx
