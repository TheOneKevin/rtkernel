#pragma once

#include <cxx/multiway_tree.h>
#include <stddef.h>

namespace cxx {

   //===-------------------------------------------------------------------===//
   // IntrusivePQueueNode

   template <typename T>
   class IntrusivePQueueNode : public IntrusiveTreeNode<T> {
   public:
      IntrusivePQueueNode(int priority) : priority(priority){};
      ~IntrusivePQueueNode() = default;

   private:
      template <typename V>
      friend class IntrusivePQueueInternal;

   protected:
      int priority;
   };

   //===-------------------------------------------------------------------===//
   // IntrusivePQueueInternal
   // Smaller "priority" value means higher priority.

   template <typename T>
   class IntrusivePQueueInternal : public IntrusiveTreeInternal<T> {
   protected:
      using InternelBase = IntrusiveTreeInternal<T>;
      using FreeNodeFunction = typename InternelBase::FreeNodeFunction;

      size_t count;

   public:
      IntrusivePQueueInternal() : InternelBase(), count(0) {}
      ~IntrusivePQueueInternal() = default;

   protected:
      size_t size() const {
         InternelBase::check_validity();
         return count;
      }

      T* top() const {
         InternelBase::check_validity();
         return InternelBase::root;
      }

      Result<void> push(T* node) {
         InternelBase::check_validity();
         if (!node) return E::INVALID_ARGUMENT;
         if (InternelBase::empty()) {
            InternelBase::root = node;
            node->parent = nullptr;
            node->children[0] = nullptr;
            node->children[1] = nullptr;
            node->idx = -1;
            count = 1;
            return {};
         }

         // insert the node to the end position (left most)
         int insert_heap_idx = count + 1;
         int parent_heap_idx = insert_heap_idx / 2;
         T* insert_parent = get_node_by_heap_index(parent_heap_idx);

         int child_idx = (insert_heap_idx % 2 == 0) ? 0 : 1;
         auto result = InternelBase::set_child_unsafe(insert_parent, node, child_idx);
         if (!result) return result;
         count += 1;

         // bubble up
         bubble_up(node);
         return {};
      }

      Result<T*> pop() {
         if (InternelBase::empty()) return nullptr;
         T* min_node = InternelBase::root;

         if (count == 1) {
            InternelBase::root = nullptr;
            count = 0;
            min_node->parent = nullptr;
            min_node->children[0] = nullptr;
            min_node->children[1] = nullptr;
            min_node->idx = -1;
            return min_node;
         }

         // find the last node
         size_t last_heap_idx = count;
         T* last_node = get_node_by_heap_index(last_heap_idx);
         T* last_parent = last_node->parent;
         int last_child_idx = last_node->idx;

         // remove the last node from the queue
         auto result = InternelBase::remove_child_unsafe(last_parent, last_child_idx);
         if (!result) return result;

         // move the last node to the root
         last_node->children[0] = InternelBase::root->children[0];
         last_node->children[1] = InternelBase::root->children[1];
         if (last_node->children[0]) {
            last_node->children[0]->parent = last_node;
            last_node->children[0]->idx = 0;
         }
         if (last_node->children[1]) {
            last_node->children[1]->parent = last_node;
            last_node->children[1]->idx = 1;
         }
         InternelBase::root = last_node;

         // remove the old root
         min_node->parent = nullptr;
         min_node->children[0] = nullptr;
         min_node->children[1] = nullptr;
         min_node->idx = -1;
         count -= 1;

         // bubble down
         bubble_down(InternelBase::root);

         return min_node;
      }

   private:
      void bubble_up(T* node) {
         if (!node) return;
         while (node->parent) {
            T* parent = node->parent;
            if (node->priority < parent->priority) {
               swap_nodes(node, parent);
            } else {
               break;
            }
         }
      }

      void bubble_down(T* node) {
         if (!node) return;
         while (true) {
            T* left = node->children[0];
            T* right = node->children[1];
            T* min_child = node;

            if (left && left->priority < min_child->priority) {
               min_child = left;
            }
            if (right && right->priority < min_child->priority) {
               min_child = right;
            }

            if (min_child == node) break;
            swap_nodes(node, min_child);
         }
      }

      void swap_nodes(T* node1, T* node2) {
         if (!node1 || !node2) return;

         T* parent_node1 = node1->parent;
         T* parent_node2 = node2->parent;
         int idx_node1 = node1->idx;
         int idx_node2 = node2->idx;

         T* left_child_node1 = node1->children[0];
         T* right_child_node1 = node1->children[1];
         T* left_child_node2 = node2->children[0];
         T* right_child_node2 = node2->children[1];

         // disattach from parent
         if (parent_node1) {
            InternelBase::remove_child_unsafe(parent_node1, idx_node1);
         }
         if (parent_node2) {
            InternelBase::remove_child_unsafe(parent_node2, idx_node2);
         }

         // disattach all children
         if (left_child_node1) InternelBase::remove_child_unsafe(node1, 0);
         if (right_child_node1) InternelBase::remove_child_unsafe(node1, 1);
         if (left_child_node2) InternelBase::remove_child_unsafe(node2, 0);
         if (right_child_node2) InternelBase::remove_child_unsafe(node2, 1);

         // swap positions and re-attach children
         if (node1 == parent_node2) {
            // swap positions
            if (!parent_node1) {
               // node1 was the root
               InternelBase::root = node2;
               node2->parent = nullptr;
               node2->idx = -1;
            } else {
               InternelBase::set_child_unsafe(parent_node1, node2, idx_node1);
            }
            InternelBase::set_child_unsafe(node2, node1, idx_node2);

            // re-attach children
            if (idx_node2 == 0) {
               if (right_child_node1) InternelBase::set_child_unsafe(node2, right_child_node1, 1);
            } else {
               if (left_child_node1) InternelBase::set_child_unsafe(node2, left_child_node1, 0);
            }

            if (left_child_node2) InternelBase::set_child_unsafe(node1, left_child_node2, 0);
            if (right_child_node2) InternelBase::set_child_unsafe(node1, right_child_node2, 1);

         } else if (node2 == parent_node1) {
            // swap positions
            if (!parent_node2) {
               // node2 was the root
               InternelBase::root = node1;
               node1->parent = nullptr;
               node1->idx = -1;
            } else {
               InternelBase::set_child_unsafe(parent_node2, node1, idx_node2);
            }
            InternelBase::set_child_unsafe(node1, node2, idx_node1);

            // re-attach children
            if (idx_node1 == 0) {
               if (right_child_node2) InternelBase::set_child_unsafe(node1, right_child_node2, 1);
            } else {
               if (left_child_node2) InternelBase::set_child_unsafe(node1, left_child_node2, 0);
            }

            if (left_child_node1) InternelBase::set_child_unsafe(node2, left_child_node1, 0);
            if (right_child_node1) InternelBase::set_child_unsafe(node2, right_child_node1, 1);

         } else {
            // swap positions
            if (!parent_node1) {
               // node1 was the root
               InternelBase::root = node2;
               node2->parent = nullptr;
               node2->idx = -1;
            } else {
               InternelBase::set_child_unsafe(parent_node1, node2, idx_node1);
            }

            if (!parent_node2) {
               // node2 was the root
               InternelBase::root = node1;
               node1->parent = nullptr;
               node1->idx = -1;
            } else {
               InternelBase::set_child_unsafe(parent_node2, node1, idx_node2);
            }

            // re-attach children
            if (left_child_node1) InternelBase::set_child_unsafe(node2, left_child_node1, 0);
            if (right_child_node1) InternelBase::set_child_unsafe(node2, right_child_node1, 1);
            if (left_child_node2) InternelBase::set_child_unsafe(node1, left_child_node2, 0);
            if (right_child_node2) InternelBase::set_child_unsafe(node1, right_child_node2, 1);
         }
      }

      /**
       * Since this pqueue is implemented with the min-heap, thus we can pretend
       * all the nodes are stored in an array (as the common min-heap implementation).
       * The heap_idx is the idx of the node in the "virtual array". To do so we can
       * locate the node quickly within O(logN) time. The root is at idx 1.
       *
       * Note that heap_idx has no relation to Node::idx. Node::idx represents the
       * idx of the node in its parent's children array (0 or 1 in this case).
       */
      T* get_node_by_heap_index(int heap_idx) {
         if (heap_idx <= 0 || heap_idx > count || !InternelBase::root) return nullptr;
         if (heap_idx == 1) return InternelBase::root;

         int parent_heap_idx = heap_idx / 2;
         T* parent = get_node_by_heap_index(parent_heap_idx);
         int child_idx = (heap_idx % 2 == 0) ? 0 : 1;
         return parent->children[child_idx];
      }
   };

   //===-------------------------------------------------------------------===//
   // IntrusivePQueue

   template <typename T>
   class IntrusivePQueue final : public IntrusivePQueueInternal<T> {
      using Base = IntrusivePQueueInternal<T>;

   public:
      IntrusivePQueue() = default;
      ~IntrusivePQueue() = default;
      size_t size() const { return Base::size(); }
      T* top() const { return Base::top(); }
      Result<void> push(T* node) { return Base::push(node); }
      Result<T*> pop() { return Base::pop(); }
      Result<void> clear(typename Base::FreeNodeFunction free) { return Base::clear_unsafe(free); }
   };

} // namespace cxx
