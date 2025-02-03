#include <cxx/hash_map.h>

#include "core/thread.h"

namespace user {

   /**
    * @brief NameServer is a singleton class that maps names to thread IDs
    */
   class NameServer {
   public:
      constexpr static int MAX_NAME_LEN = core::thread::Thread::MAX_NAME_LEN;

   private:
      cxx::HashMap<const char*, int, MAX_NAME_LEN> name_to_tid;

      NameServer();
      ~NameServer() = default;
      NameServer(const NameServer&) = delete;
      NameServer& operator=(const NameServer&) = delete;

   public:
      static NameServer& getInstance();
      void register_name(const char* name, int tid);
      void unregister_name(const char* name);
      int lookup_name(const char* name);
   };

} // namespace user
