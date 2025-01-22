#pragma once

#include <cxx/type_traits.h>
#include <libkernel/status.h>
#include <stddef.h>

namespace cxx {

   //===-------------------------------------------------------------------===//
   // has_member_numberofways_

   namespace {
      template <typename, typename = void>
      struct has_member_numberofways_ : cxx::false_type {};

      template <typename T>
      struct has_member_numberofways_<T, cxx::void_t<decltype(&T::NumberOfWays)>>
            : cxx::true_type {};
   }; // namespace

   //===-------------------------------------------------------------------===//
   // IntrusiveTreeNode

   template <typename T, int N = 2>
   class IntrusiveTreeNode {
   public:
      static constexpr int NumberOfWays = N;

      IntrusiveTreeNode() : idx(-1), parent(nullptr) {
         for (int i = 0; i < N; ++i) {
            children[i] = nullptr;
         }
      }

      ~IntrusiveTreeNode() {
         parent = nullptr;
         for (int i = 0; i < N; ++i) {
            children[i] = nullptr;
         }
      }

   private:
      template <typename V>
      friend class IntrusiveTreeInternal;

   protected:
      int idx;
      T* parent;
      T* children[N];
   };

   //===-------------------------------------------------------------------===//
   // IntrusiveTreeInternal

   template <typename T>
   class IntrusiveTreeInternal {
   protected:
      using FreeNodeFunction = void (*)(T*);
      T* root;

   protected:
      static consteval void check_validity() {
         static_assert(has_member_numberofways_<T>::value,
                       "IntrusiveTreeInternal must be used with a type T that has a static "
                       "member NumberOfWays (e.g. 'static constexpr int NumberOfWays = ...;').");
         static_assert(is_base_of_v<IntrusiveTreeNode<T, T::NumberOfWays>, T>,
                       "T must inherit from IntrusiveTreeNode<T, T::NumberOfWays>.");
      }

   public:
      IntrusiveTreeInternal() : root(nullptr) {}
      ~IntrusiveTreeInternal() = default;

   protected:
      bool empty() const {
         check_validity();
         return root == nullptr;
      }

      T* get_root() const {
         check_validity();
         return root;
      }

      // Return the number of children of the given parent.
      Result<int> child_count_unsafe(T* parent) const {
         check_validity();
         if (!parent) return E::INVALID_ARGUMENT;
         int count = 0;
         for (int idx = 0; idx < T::NumberOfWays; ++idx) {
            if (parent->children[idx] != nullptr) {
               ++count;
            }
         }
         return count;
      }

      // Return the the child at idx of the given parent.
      // If success and return nullptr, means there is no child at idx.
      Result<T*> get_child_unsafe(T* parent, int idx) const {
         check_validity();
         if (!parent || idx < 0 || idx >= T::NumberOfWays) {
            return E::INVALID_ARGUMENT;
         }
         return parent->children[idx];
      }

      // Return the parent of the given node.
      Result<T*> get_parent_unsafe(T* node) const {
         check_validity();
         if (!node) return E::INVALID_ARGUMENT;
         return node->parent;
      }

      // Remove the child from its current parent and attach it the given new parent.
      // Return INVALID if the given parent has a child at idx.
      Result<void> set_child_unsafe(T* parent, T* child, int idx) {
         check_validity();
         if (!parent || !child || idx < 0 || idx >= T::NumberOfWays) {
            return E::INVALID_ARGUMENT;
         }
         if (parent->children[idx]) {
            return E::INVALID;
         }
         if (child->parent) {
            auto result = remove_child_unsafe(child->parent, child->idx);
            if (!result) return {};
         }
         child->idx = idx;
         child->parent = parent;
         parent->children[idx] = child;
         return {};
      }

      // Remove and return the the child at idx of the given parent.
      // Only disattach the child from its parent, will not clean it.
      // If success and return nullptr, means there is no child at idx.
      Result<T*> remove_child_unsafe(T* parent, int idx) {
         check_validity();
         if (!parent || idx < 0 || idx >= T::NumberOfWays) {
            return E::INVALID_ARGUMENT;
         }
         T* remove = parent->children[idx];
         if (remove) {
            remove->idx = -1;
            remove->parent = nullptr;
            parent->children[idx] = nullptr;
         }
         return remove;
      }

      // Clear the tree
      Result<void> clear_unsafe(FreeNodeFunction free) {
         check_validity();
         if (!free) return E::INVALID_ARGUMENT;
         for (auto child : root->children) {
            if (!child) continue;
            free_node(child, free);
            free(child);
         }
         root = nullptr;
      }

   private:
      // free the node and all its children with function free
      void free_node(T* node, FreeNodeFunction free) {
         if (!node || !free) return;
         for (auto child : node->children) {
            if (!child) continue;
            free_node(child, free);
            free(child);
         }
      }
   };

   //===-------------------------------------------------------------------===//
   // IntrusiveTree

   template <typename T>
   class IntrusiveTree final : public IntrusiveTreeInternal<T> {
      using Base = IntrusiveTreeInternal<T>;

   public:
      IntrusiveTree() : Base() {}
      ~IntrusiveTree() = default;
      Result<T*> root() { return Base::get_root(); }
      Result<int> child_count(T* parent) { return Base::child_count_unsafe(parent); }
      Result<T*> get_child(T* parent, int idx) { return Base::get_child_unsafe(parent, idx); }
      Result<T*> get_parent(T* node) { return Base::get_parent_unsafe(node); }
      Result<void> set_child(T* parent, T* child, int idx) {
         Base::set_child_unsafe(parent, child, idx);
      }
      Result<T*> remove_child(T* parent, int idx) { return Base::remove_child_unsafe(parent, idx); }
      Result<void> clear(typename Base::FreeNodeFunction free) { Base::clear_unsafe(free); }
   };

} // namespace cxx
