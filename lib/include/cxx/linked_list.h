#pragma once

#include <cxx/type_traits.h>
#include <cxx/util.h>
#include <stddef.h>

namespace cxx {

   template <typename T, int N>
   class IntrusiveListNode;

   template <typename T, int i>
   class IntrusiveListInternal;

   //===-------------------------------------------------------------------===//
   // has_member_numberoflists_

   namespace {
      template <class, class = void>
      struct has_member_numberoflists_ : cxx::false_type {};

      template <class T>
      struct has_member_numberoflists_<T, cxx::void_t<decltype(&T::NumberOfLists)>>
            : cxx::true_type {};
   }; // namespace

   //===-------------------------------------------------------------------===//
   // IntrusiveListNode

   /**
    * @brief A node for an intrusive list. Classes that want to be used in an
    *        intrusive list must inherit from this class.
    *
    * @tparam T The type of the node. If T is a RefPtr, then T is the type of the
    *           RefPtr, otherwise T is the type of the pointer.
    * @tparam N The number of lists this node is in. Defaults to 1.
    */
   template <typename T, int N = 1>
   class IntrusiveListNode {
   public:
      constexpr static int NumberOfLists = N;

   private:
      template <typename V, int i>
      friend class IntrusiveListInternal;

   public:
      IntrusiveListNode() : next{nullptr}, prev{nullptr} {};
      ~IntrusiveListNode() {
         for(int i = 0; i < N; ++i) {
            next[i] = nullptr;
            prev[i] = nullptr;
         }
      }

   private:
      template <int i = 0>
      void insert_after(T* node) {
         static_assert(i < N);
         if(node == nullptr || node == this) return;
         node->next[i] = next[i];
         node->prev[i] = this;
         next[i]->prev[i] = node;
         next[i] = node;
      }
      template <int i = 0>
      void insert_before(T* node) {
         static_assert(i < N);
         if(node == nullptr || node == this) return;
         node->prev[i] = prev[i];
         node->next[i] = this;
         prev[i]->next[i] = node;
         prev[i] = node;
      }

   private:
      T* next[N];
      T* prev[N];
   };

   //===-------------------------------------------------------------------===//
   // IntrusiveListInternal

   template <typename T, int i = 0>
   class IntrusiveListInternal {
   protected:
      T* root;

   protected:
      static consteval void check_validity() {
         static_assert(has_member_numberoflists_<T>::value,
                       "IntrusiveListInternal must be used with a type T such that T has a static "
                       "member NumberOfLists");
         static_assert(is_base_of_v<IntrusiveListNode<T, T::NumberOfLists>, T>,
                       "IntrusiveListInternal must be used with a type T such that T inherits from "
                       "IntrusiveListNode");
         static_assert(i < T::NumberOfLists,
                       "IntrusiveListInternal must be used with a type T such that i < "
                       "T::NumberOfLists");
      }

   public:
      /// Iterator for the list
      struct iterator;

   public:
      // Returns if this list is empty.
      bool empty() const {
         check_validity();
         return root == nullptr;
      }
      // Returns an iterator to the beginning of the list.
      iterator begin() const {
         check_validity();
         return iterator(root, false);
      }
      // Returns an iterator to the end of the list.
      iterator end() const {
         check_validity();
         return iterator(root, root != nullptr);
      }
      // Get list size
      size_t size() const {
         check_validity();
         size_t size = 0;
         for(auto it = begin(); it != end(); ++it, ++size);
         return size;
      }

   protected:
      // Constructs an empty list.
      IntrusiveListInternal() : root{nullptr} {};
      // Returns a reference to the data contained in the first node.
      T* first_unsafe() const {
         check_validity();
         return root;
      }
      // Returns a reference to the data contained in the last node.
      T* last_unsafe() const {
         check_validity();
         if(root == nullptr) return nullptr;
         return root->prev[i];
      }
      // Inserts new_node before node. Does nothing if the
      // node is nullptr or equal to new_node.
      void insert_before_unsafe(T* node, T* new_node) {
         check_validity();
         if(node == nullptr || new_node == nullptr || node == new_node) return;
         node->prev[i]->next[i] = new_node;
         new_node->prev[i] = node->prev[i];
         new_node->next[i] = node;
         node->prev[i] = new_node;
      }
      // Remove node from the list. Does nothing if the node is nullptr.
      void remove_unsafe(T* node) {
         check_validity();
         if(node == nullptr) return;
         if(node == root) root = root->next[i];
         if(node->prev[i] != nullptr) node->prev[i]->next[i] = node->next[i];
         if(node->next[i] != nullptr) node->next[i]->prev[i] = node->prev[i];
         node->prev[i] = nullptr;
         node->next[i] = nullptr;
      }
      // push_front but with raw pointers
      void push_front_unsafe(T* node) {
         check_validity();
         if(root == nullptr) {
            root = node;
            node->prev[i] = node;
            node->next[i] = node;
         } else {
            insert_before_unsafe(root, node);
            root = node;
         }
      }
      // push_back but with raw pointers
      void push_back_unsafe(T* node) {
         check_validity();
         if(root == nullptr) {
            root = node;
            node->prev[i] = node;
            node->next[i] = node;
         } else {
            insert_before_unsafe(root, node);
         }
      }
      // pop_front but with raw pointers
      T* pop_front_unsafe() {
         check_validity();
         T* node = root;
         if(root == nullptr) // Size of list is 0
            return nullptr;
         if(root->next[i] == root) { // Size of list is 1
            root = nullptr;
            return node;
         }
         root = root->next[i];
         remove_unsafe(node);
         return node;
      }
      // pop_back but with raw pointers
      T* pop_back_unsafe() {
         check_validity();
         T* node = root->prev[i];
         if(root == nullptr) // Size of list is 0
            return nullptr;
         if(root == node) { // Size of list is 1
            root = nullptr;
            return node;
         }
         remove_unsafe(node);
         if(node == root) root = nullptr;
         return node;
      }

   public:
      // An iterator for the list, implements required iterator functions.
      struct iterator {
         T* operator*() const { return list; }
         T* operator->() const { return list; }
         iterator& operator++() {
            flag = true;
            list = list->next[i];
            return *this;
         }
         bool operator==(const iterator& a) const { return list == a.list && flag == a.flag; };
         bool operator!=(const iterator& a) const { return list != a.list || flag != a.flag; };

      private:
         friend class IntrusiveListInternal;
         iterator(T* x, bool flag) : list{x}, flag{flag} {};

      private:
         T* list;
         bool flag;
      };
   };

   //===-------------------------------------------------------------------===//
   // IntrusiveList<T> where T inherits from IntrusiveListNode

   /**
    * @brief An intrusive list. T must inherit from IntrusiveListNode.
    *
    * @tparam T The type of the node. T must inherit from IntrusiveListNode.
    * @tparam i The index of the list. Must be less than T::NumberOfLists.
    */
   template <typename T, int i = 0>
   class IntrusiveList final : public IntrusiveListInternal<T, i> {
      using Base = IntrusiveListInternal<T, i>;

   public:
      IntrusiveList() : Base{} {};
      ~IntrusiveList() {}
      T* first() const { return Base::first_unsafe(); }
      T* last() const { return Base::last_unsafe(); }
      void push_front(T* node) { Base::push_front_unsafe(node); }
      void push_back(T* node) { Base::push_back_unsafe(node); }
      T* pop_front() { return Base::pop_front_unsafe(); }
      T* pop_back() { return Base::pop_back_unsafe(); }
      T* remove(T* node) {
         Base::remove_unsafe(node);
         return node;
      }
      void insert_before(T* inspt, T* node) {
         Base::insert_before_unsafe(inspt, node);
         if(inspt == Base::root) Base::root = node;
      }
   };

} // namespace cxx
