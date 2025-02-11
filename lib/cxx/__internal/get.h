#include <cxx/__internal/tuple.h>

namespace cxx {

   template<int N, typename T>
   auto get(T&);

   template<int N, typename... Ts>
   auto get(tuple<Ts...>& tup) {
      return tup.template get<N>();
   }

}