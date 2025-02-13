#pragma once

#include <cxx/concepts.h>
#include <cxx/util.h>
#include <stddef.h>

namespace cxx {

   //===-------------------------------------------------------------------===//
   // Type constraints for IntrusiveList

   template <typename T, int N = 1>
   class IntrusiveListNode;

   template <typename T>
   concept HasNumberOfLists = requires(T&& t) {
      { t.NumberOfLists } -> same_as<const int&>;
   };

   template <typename T, int i>
   concept IsIntrusiveNode =
         HasNumberOfLists<T> && is_base_of_v<IntrusiveListNode<T, T::NumberOfLists>, T> &&
         (i < T::NumberOfLists) && (i >= 0);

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
   template <typename T, int N>
   class IntrusiveListNode {
   public:
      constexpr static int NumberOfLists = N;

   private:
      template <typename V, int i>
         requires IsIntrusiveNode<V, i>
      friend class IntrusiveList;

   public:
      constexpr IntrusiveListNode() {
         for (int i = 0; i < N; ++i) {
            next[i] = nullptr;
            prev[i] = nullptr;
         }
      }
      constexpr ~IntrusiveListNode() {
         for (int i = 0; i < N; ++i) {
            next[i] = nullptr;
            prev[i] = nullptr;
         }
      }

   private:
      T* next[N];
      T* prev[N];
   };

   //===-------------------------------------------------------------------===//
   // IntrusiveList

   /**
    * @brief An intrusive list. T must inherit from IntrusiveListNode. This is
    *        implemented as a circularly linked list, therefore both front and
    *        back operations are `O(1)`, like a dequeue.
    *
    * @tparam T The type of the node. T must inherit from IntrusiveListNode.
    * @tparam i The index of the list. Must be less than T::NumberOfLists.
    */
   template <typename T, int i = 0>
      requires IsIntrusiveNode<T, i>
   class IntrusiveList {
   private:
      T* root;

   public:
      /// @brief Iterator for the list
      struct iterator;
      IntrusiveList() : root{nullptr} {};
      DELETE_COPY(IntrusiveList);
      IntrusiveList(IntrusiveList&& other) {
         root = other.root;
         other.root = nullptr;
      }
      IntrusiveList& operator=(IntrusiveList&& other) {
         root = other.root;
         other.root = nullptr;
         return *this;
      }
      ~IntrusiveList() { root = nullptr; }

   public:
      /// @brief Returns if this list is empty.
      bool empty() const { return root == nullptr; }
      /// @brief Returns an iterator to the beginning of the list.
      iterator begin() const { return iterator(root, false); }
      /// @brief Returns an iterator to the end of the list.
      iterator end() const { return iterator(root, root != nullptr); }
      /// @brief Get list size
      size_t size() const {
         size_t size = 0;
         for (auto it = begin(); it != end(); ++it, ++size);
         return size;
      }
      /// @brief Returns a reference to the data contained in the first node.
      T* first() const { return root; }
      /// @brief Returns a reference to the data contained in the last node.
      T* last() const {
         if (root == nullptr) return nullptr;
         return root->prev[i];
      }
      /// @brief Remove node from the list. Does nothing if the node is nullptr.
      T* remove(T* node) {
         if (node == nullptr) return node;
         if (node->prev[i]) node->prev[i]->next[i] = node->next[i];
         if (node->next[i]) node->next[i]->prev[i] = node->prev[i];
         if (node == root) {
            root = node->next[i];
            if (root == node) root = nullptr;
         }
         node->prev[i] = nullptr;
         node->next[i] = nullptr;
         return node;
      }
      /// @brief Inserts node into the start of the list
      void push_front(T* node) {
         if (node == nullptr || node == root) return;
         if (root == nullptr) {
            make_circular(node);
            root = node;
         } else {
            insert_before(root, node);
            root = node;
         }
      }
      /// @brief Inserts node into the back of the list
      void push_back(T* node) {
         if (node == nullptr || node == root) return;
         make_circular(node);
         if (root == nullptr) {
            root = node;
         } else {
            insert_before(root, node);
         }
      }
      /// @brief Pops the first element off the list (i.e., the root)
      T* pop_front() {
         auto tmp = root;
         // a. Handle zero and one-element lists
         if (root == nullptr) return nullptr;
         if (is_circular(root)) {
            root = nullptr;
            return tmp;
         }
         // b. General case: Move the root forward, then remove the root.
         root = root->next[i];
         return remove(tmp);
      }
      /// @brief Pops the last element off the list
      T* pop_back() {
         // a. Handle zero and one-element lists
         if (root == nullptr) return nullptr;
         if (is_circular(root)) {
            auto tmp = root;
            root = nullptr;
            return tmp;
         }
         // b. General case: Remove the root's previous node.
         return remove(root->prev[i]);
      }
      /// @brief Appends the `other` list into the tail of the current list
      void append(IntrusiveList<T, i> other) {
         // a. Handle zero and one-element lists
         if (other.root == nullptr) return;
         if (is_circular(other.root)) return push_back(other.root);
         if (root == nullptr) {
            root = other.root;
            return;
         }
         if (is_circular(root)) {
            other.push_front(root);
            return;
         }
         // b. Break the join between root and tail of this list...
         auto tail = root->prev[i];
         auto other_tail = other.root->prev[i];
         // ...and join it with the other list's root...
         tail->next[i] = other.root;
         other.root->prev[i] = tail;
         // ...then join the other list's tail to this list's root...
         other_tail->next[i] = root;
         root->prev[i] = other_tail;
      }

   public:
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
         friend class IntrusiveList;
         iterator(T* x, bool flag) : list{x}, flag{flag} {};

      private:
         T* list;
         bool flag;
      };

   private:
      /// @brief Insert `node` after `this_node`
      void insert_after(T* this_node, T* node) {
         if (this_node == nullptr || node == nullptr || node == this_node) return;
         node->next[i] = this_node->next[i];
         node->prev[i] = this_node;
         if (this_node->next[i] != nullptr) this_node->next[i]->prev[i] = node;
         this_node->next[i] = node;
      }
      /// @brief Insert `node` before `this_node`
      void insert_before(T* this_node, T* node) {
         if (this_node == nullptr || node == nullptr || node == this_node) return;
         node->prev[i] = this_node->prev[i];
         node->next[i] = this_node;
         if (this_node->prev[i] != nullptr) this_node->prev[i]->next[i] = node;
         this_node->prev[i] = node;
      }
      /// @brief Makes `this_node` point to itself
      void make_circular(T* this_node) {
         this_node->prev[i] = this_node;
         this_node->next[i] = this_node;
      }
      /// @brief Is `this_node` circular?
      bool is_circular(T* this_node) {
         return this_node->prev[i] == this_node && this_node->next[i] == this_node;
      }
   };

} // namespace cxx
