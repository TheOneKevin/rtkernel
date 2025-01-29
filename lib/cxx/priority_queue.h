#pragma once

#include <stddef.h>
#include <cxx/type_traits.h>
#include <libkernel/assert.h>

namespace cxx {

   //===-------------------------------------------------------------------===//
   // has_member_IsIntrusivePQueueNode_

   namespace {
      template <typename, typename = void>
      struct has_member_IsIntrusivePQueueNode_ : cxx::false_type {};

      template <typename T>
      struct has_member_IsIntrusivePQueueNode_<T,
         cxx::void_t<decltype(&T::IsIntrusivePQueueNode)>> : cxx::true_type {};
   }; // namespace

   //===-------------------------------------------------------------------===//
   // IntrusivePQueueNode

   /**
    * @brief A node for an intrusive priority queue. Classes that want to be
    *        used in an intrusive priority queue must inherit from this class.
    *
    * @tparam T The type of the node. If T is a RefPtr, then T is the type of the
    *           RefPtr, otherwise T is the type of the pointer.
    */
   template <typename T>
   class IntrusivePQueueNode {
   public:
      static constexpr bool IsIntrusivePQueueNode = true;

      IntrusivePQueueNode(int priority)
         : parent(nullptr), idx(-1), priority(priority)
      {
         children[0] = nullptr;
         children[1] = nullptr;
      };

      ~IntrusivePQueueNode() = default;

      void change_priority(int new_priority) {
         priority = new_priority;
      }

   private:
      template <typename V>
      friend class IntrusivePQueueInternal;

   protected:
      T* parent;
      T* children[2];
      int idx;
      int priority;
   };

   //===-------------------------------------------------------------------===//
   // IntrusivePQueueInternal
   // Smaller "priority" value means higher priority.

   template <typename T>
   class IntrusivePQueueInternal {
   protected:
      using FreeNodeFunction = void (*)(T*);

      T* root;
      size_t count;

   protected:
      static consteval void check_validity() {
         static_assert(has_member_IsIntrusivePQueueNode_<T>::value,
                       "IntrusivePQueueInternal must be used with a type T that "
                       "has a static member IsIntrusivePQueueNode "
                       "(e.g. 'static constexpr bool IsIntrusivePQueueNode = true;').");
         static_assert(is_base_of_v<IntrusivePQueueNode<T>, T>,
                       "T must inherit from IntrusivePQueueNode<T>.");
      }

   public:
      IntrusivePQueueInternal() : root(nullptr), count(0) {}
      ~IntrusivePQueueInternal() = default;

   protected:
      size_t size() const {
         check_validity();
         return count;
      }

      bool empty() const {
         check_validity();
         return root == nullptr;
      }

      T* top() const {
         check_validity();
         return root;
      }

      void push(T* node) {
         check_validity();
         assert(node, "node is nullptr");

         if (empty()) {
            root = node;
            node->parent = nullptr;
            node->children[0] = nullptr;
            node->children[1] = nullptr;
            node->idx = -1;
            count = 1;
            return;
         }

         // insert the node to the end position (left most)
         size_t insert_heap_idx = count + 1;
         size_t parent_heap_idx = insert_heap_idx / 2;
         T* insert_parent = get_node_by_heap_index(parent_heap_idx);

         node->parent = insert_parent;
         node->idx = (insert_heap_idx % 2 == 0) ? 0 : 1;
         insert_parent->children[node->idx] = node;
         count += 1;

         // bubble up
         bubble_up(node);
      }

      T* pop() {
         if (empty()) return nullptr;
         T* min_node = root;

         if (count == 1) {
            root = nullptr;
            count = 0;
            min_node->parent = nullptr;
            min_node->children[0] = nullptr;
            min_node->children[1] = nullptr;
            min_node->idx = -1;
            return min_node;
         }

         // find the last node and detach it from the queue
         size_t last_heap_idx = count;
         T* last_node = get_node_by_heap_index(last_heap_idx);
         last_node->parent->children[last_node->idx] = nullptr;
         last_node->parent = nullptr;

         // move the last node to the root
         last_node->children[0] = root->children[0];
         last_node->children[1] = root->children[1];
         if (last_node->children[0]) {
            last_node->children[0]->parent = last_node;
         }
         if (last_node->children[1]) {
            last_node->children[1]->parent = last_node;
         }
         root = last_node;

         // remove the old root
         min_node->parent = nullptr;
         min_node->children[0] = nullptr;
         min_node->children[1] = nullptr;
         min_node->idx = -1;
         count -= 1;

         // bubble down
         bubble_down(root);

         return min_node;
      }

   private:
      void bubble_up(T* node) {
         assert(node, "node is nullptr");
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
         assert(node, "node is nullptr");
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
         assert(node1, "node1 is nullptr");
         assert(node2, "node2 is nullptr");

         if (node1 == node2) return;

         T* node1_parent = node1->parent;
         T* node2_parent = node2->parent;
         int node1_idx = node1->idx;
         int node2_idx = node2->idx;

         T* node1_left_child = node1->children[0];
         T* node1_right_child = node1->children[1];
         T* node2_left_child = node2->children[0];
         T* node2_right_child = node2->children[1];

         // detach all children
         if (node1_left_child) {
            node1_left_child->parent = nullptr;
            node1->children[0] = nullptr;
         }
         if (node1_right_child) {
            node1_right_child->parent = nullptr;
            node1->children[1] = nullptr;
         }
         if (node2_left_child) {
            node2_left_child->parent = nullptr;
            node2->children[0] = nullptr;
         }
         if (node2_right_child) {
            node2_right_child->parent = nullptr;
            node2->children[1] = nullptr;
         }

         // swap positions and re-attach children
         if (node1 == node2_parent) {
            // swap positions
            if (!node1_parent) {
               // node1 was the root
               root = node2;
               node2->parent = nullptr;
               node2->idx = -1;
            } else {
               node2->parent = node1_parent;
               node2->idx = node1_idx;
               node1_parent->children[node1_idx] = node2;
            }
            node1->parent = node2;
            node1->idx = node2_idx;
            node2->children[node2_idx] = node1;

            // re-attach children
            if (node2_idx == 0) {
               node2->children[1] = node1_right_child;
               if (node1_right_child) {
                  node1_right_child->parent = node2;
               }
            } else {
               node2->children[0] = node1_left_child;
               if (node1_left_child) {
                  node1_left_child->parent = node2;
               }
            }

            node1->children[0] = node2_left_child;
            if (node2_left_child) {
               node2_left_child->parent = node1;
            }

            node1->children[1] = node2_right_child;
            if (node2_right_child) {
               node2_right_child->parent = node1;
            }

         } else if (node2 == node1_parent) {
            // swap positions
            if (!node2_parent) {
               // node2 was the root
               root = node1;
               node1->parent = nullptr;
               node1->idx = -1;
            } else {
               node2_parent->children[node2_idx] = node1;
               node1->parent = node2_parent;
               node1->idx = node2_idx;
            }
            node1->children[node1_idx] = node2;
            node2->parent = node1;
            node2->idx = node1_idx;

            // re-attach children
            if (node1_idx == 0) {
               node1->children[1] = node2_right_child;
               if (node2_right_child) {
                 node2_right_child->parent = node1;
               }
            } else {
               node1->children[0] = node2_left_child;
               if (node2_left_child) {
                 node2_left_child->parent = node1;
               }
            }

            node2->children[0] = node1_left_child;
            if (node1_left_child) {
               node1_left_child->parent = node2;
            }

            node2->children[1] = node1_right_child;
            if (node1_right_child) {
               node1_right_child->parent = node2;
            }

         } else {
            // swap positions
            if (!node1_parent) {
               // node1 was the root
               root = node2;
               node2->parent = nullptr;
               node2->idx = -1;
            } else {
               node2->parent = node1_parent;
               node2->idx = node1_idx;
               node1_parent->children[node1_idx] = node2;
            }

            if (!node2_parent) {
               // node2 was the root
               root = node1;
               node1->parent = nullptr;
               node1->idx = -1;
            } else {
               node1->parent = node2_parent;
               node1->idx = node2_idx;
               node2_parent->children[node2_idx] = node1;
            }

            // re-attach children
            node1->children[0] = node2_left_child;
            if (node2_left_child) {
               node2_left_child->parent = node1;
            }

            node1->children[1] = node2_right_child;
            if (node2_right_child) {
               node2_right_child->parent = node1;
            }

            node2->children[0] = node1_left_child;
            if (node1_left_child) {
               node1_left_child->parent = node2;
            }

            node2->children[1] = node1_right_child;
            if (node1_right_child) {
               node1_right_child->parent = node2;
            }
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
      T* get_node_by_heap_index(size_t heap_idx) {
         if (heap_idx <= 0 || heap_idx > count || !root) return nullptr;
         if (heap_idx == 1) return root;

         size_t parent_heap_idx = heap_idx / 2;
         T* parent = get_node_by_heap_index(parent_heap_idx);
         size_t child_idx = (heap_idx % 2 == 0) ? 0 : 1;
         return parent->children[child_idx];
      }
   };

   //===-------------------------------------------------------------------===//
   // IntrusivePQueue<T> where T inherits from IntrusivePQueueNode

   /**
    * @brief An intrusive priority queue.
    *
    * @tparam T The type of the node. T must inherit from IntrusivePQueueNode.
    */
   template <typename T>
   class IntrusivePQueue final : public IntrusivePQueueInternal<T> {
      using Base = IntrusivePQueueInternal<T>;

   public:
      IntrusivePQueue() = default;
      ~IntrusivePQueue() = default;
      size_t size() const { return Base::size(); }
      bool empty() const { return Base::empty(); }
      T* top() const { return Base::top(); }
      void push(T* node) { return Base::push(node); }
      T* pop() { return Base::pop(); }
   };

} // namespace cxx
