#pragma once

#include <cxx/linked_list.h>
#include <cxx/operation.h>
#include <cxx/string.h>
#include <libkernel/assert.h>
#include <stddef.h>
#include <stdint.h>

namespace cxx {

   //===-------------------------------------------------------------------===//
   // Default hash function

   template <typename T, typename Enable = void>
   struct hash;

   // Integral types
   template <typename T>
   struct hash<T, typename enable_if<is_integral_v<T>>::type> {
      constexpr size_t operator()(T value) const noexcept { return static_cast<size_t>(value); }
   };

   // Pointer types
   template <typename T>
   struct hash<T *> {
      constexpr size_t operator()(T *ptr) const noexcept { return reinterpret_cast<size_t>(ptr); }
   };

   // C style string (FNV-1a hash used by LLVM)
   template <>
   struct hash<const char *> {
      constexpr size_t operator()(const char *str) const noexcept {
         constexpr size_t FNV_offset_basis = 14695981039346656037ULL;
         constexpr size_t FNV_prime = 1099511628211ULL;

         size_t hash = FNV_offset_basis;
         while (*str) {
            hash ^= static_cast<unsigned char>(*str++);
            hash *= FNV_prime;
         }
         return hash;
      }
   };

   // Object types with operator() defined
   template <typename T>
   struct hash<T, typename enable_if<is_class_v<T>>::type> {
      constexpr size_t operator()(const T &obj) const noexcept { return obj(); }
   };

   //===-------------------------------------------------------------------===//
   // HashMapNode
   template <typename K, typename V, size_t StrLen = 0, typename Enable = void>
   struct HashMapNode;

   template <size_t StrLen>
   struct HashMapNode<const char *, const char *, StrLen, typename enable_if<(StrLen > 0)>::type>
         : public IntrusiveListNode<HashMapNode<const char *, const char *, StrLen>>
   {
      char key[StrLen];
      char value[StrLen];

      HashMapNode(const char *k, const char *v) : IntrusiveListNode<HashMapNode>() {
         cxx::strncpy(key, k, StrLen);
         cxx::strncpy(value, v, StrLen);
      }
   };

   template <typename V, size_t StrLen>
   struct HashMapNode<const char *, V, StrLen,
                      typename enable_if<(StrLen > 0) && !is_same_v<V, const char *>>::type>
         : public IntrusiveListNode<HashMapNode<const char *, V, StrLen>>
   {
      char key[StrLen];
      V value;

      HashMapNode(const char *k, const V &v) : IntrusiveListNode<HashMapNode>(), value(v) {
         cxx::strncpy(key, k, StrLen);
      }
   };

   template <typename K, size_t StrLen>
   struct HashMapNode<K, const char *, StrLen,
                      typename enable_if<(StrLen > 0) && !is_same_v<K, const char *>>::type>
         : public IntrusiveListNode<HashMapNode<K, const char *, StrLen>>
   {
      K key;
      char value[StrLen];

      HashMapNode(const K &k, const char *v) : IntrusiveListNode<HashMapNode>(), key(k) {
         cxx::strncpy(value, v, StrLen);
      }
   };

   template <typename K, typename V>
   struct HashMapNode<K, V, 0, typename enable_if<!is_same_v<K, const char *> && 
                                                  !is_same_v<V, const char *>>::type>
         : public IntrusiveListNode<HashMapNode<K, V, 0>>
   {
      K key;
      V value;

      HashMapNode(const K &k, const V &v) : IntrusiveListNode<HashMapNode>(), key(k), value(v) {}
   };

   //===-------------------------------------------------------------------===//
   // HashMapInternal

   template <typename K,
             typename V,
             size_t StrLen = 0,
             typename Hash = cxx::hash<K>,
             typename KeyEqual = cxx::equal_to<K>,
             size_t NumBuckets = 1024>
   class HashMapInternal {
   private:
      using List = IntrusiveList<HashMapNode<K, V, StrLen>>;
      using Node = HashMapNode<K, V, StrLen>;
      using FreeFunc = void (*)(Node *);

      Hash hasher;
      KeyEqual key_equal;
      List table[NumBuckets];
      FreeFunc free_func;

   public:
      HashMapInternal(FreeFunc free_func) : free_func(free_func) {};

      ~HashMapInternal() {
         for (size_t i = 0; i < NumBuckets; ++i) {
            while (!table[i].empty()) {
               Node *node = table[i].pop_front();
               free_func(node);
            }
         }
      };

      void insert(Node *node) {
         assert(node, "Node is null");
         size_t index = hasher(node->key) % NumBuckets;
         table[index].push_back(node);
      }

      Node* find(const K &key) const {
         size_t index = hasher(key) % NumBuckets;
         for (const auto &node : table[index]) {
            if (key_equal(node->key, key)) {
               return node;
            }
         }
         return nullptr;
      }

      Node* remove(const K &key) {
         size_t index = hasher(key) % NumBuckets;
         for (const auto &node : table[index]) {
            if (key_equal(node->key, key)) {
               table[index].remove(node);
               return node;
            }
         }
         return nullptr;
      }
   };

   //===-------------------------------------------------------------------===//
   // HashMap

   template <typename K,
             typename V,
             size_t StrLen,
             typename Enable = void,
             typename Hash = cxx::hash<K>,
             typename KeyEqual = cxx::equal_to<K>,
             size_t NumBuckets = 1024>
   class HashMap;

   template <size_t StrLen>
   class HashMap<const char *, const char *, StrLen, typename enable_if<(StrLen > 0)>::type>
         : public HashMapInternal<const char *, const char *, StrLen>
   {
      using Node = HashMapNode<const char *, const char *, StrLen>;
      using FreeFunc = void (*)(Node *);
   public:
      HashMap(FreeFunc free_func) : HashMapInternal<const char *, const char *, StrLen>(free_func) {}
   };

   template <typename V, size_t StrLen>
   class HashMap<const char *, V, StrLen,
                 typename enable_if<(StrLen > 0) && !is_same_v<V, const char *>>::type>
         : public HashMapInternal<const char *, V, StrLen>
   {
      using Node = HashMapNode<const char *, V, StrLen>;
      using FreeFunc = void (*)(Node *);
   public:
      HashMap(FreeFunc free_func) : HashMapInternal<const char *, V, StrLen>(free_func) {}
   };

   template <typename K, size_t StrLen>
   class HashMap<K, const char *, StrLen,
                 typename enable_if<(StrLen > 0) && !is_same_v<K, const char *>>::type>
         : public HashMapInternal<K, const char *, StrLen>
   {
      using Node = HashMapNode<K, const char *, StrLen>;
      using FreeFunc = void (*)(Node *);
   public:
      HashMap(FreeFunc free_func) : HashMapInternal<K, const char *, StrLen>(free_func) {}
   };

   template <typename K, typename V, typename Hash, typename KeyEqual>
   class HashMap<K, V, 0, typename enable_if<!is_same_v<K, const char *> &&
                                             !is_same_v<V, const char *>>::type, Hash, KeyEqual>
         : public HashMapInternal<K, V, 0, Hash, KeyEqual>
   {
      using Node = HashMapNode<K, V, 0>;
      using FreeFunc = void (*)(Node *);
   public:
      HashMap(FreeFunc free_func) : HashMapInternal<K, V, 0>(free_func) {}
   };

} // namespace cxx
