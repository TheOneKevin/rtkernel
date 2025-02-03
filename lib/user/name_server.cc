#include <cxx/hash_map.h>
#include <cxx/new.h>
#include <user/name_server.h>

#include "core/slab.h"

using namespace user;
using HashNode = cxx::HashMapNode<const char*, int, NameServer::MAX_NAME_LEN>;

// FIXME(frank): Free node when the slab allocator is implemented
void free_hash_node(HashNode* node) { (void)node; }

NameServer::NameServer() : name_to_tid(free_hash_node) {}

NameServer& NameServer::getInstance() {
   static NameServer instance;
   return instance;
}

void NameServer::register_name(const char* name, int tid) {
   auto buf = core::slab::alloc<HashNode>();
   assert(buf, "Failed to allocate buffer for register_name()");
   HashNode* node = new (buf.unwrap()) HashNode(name, tid);
   name_to_tid.insert(node);
}

void NameServer::unregister_name(const char* name) {
   HashNode* node = name_to_tid.remove(name);
   free_hash_node(node);
}

int NameServer::lookup_name(const char* name) {
   HashNode* node = name_to_tid.find(name);
   return node ? node->value : -1;
}
