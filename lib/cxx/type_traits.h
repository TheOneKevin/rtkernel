#pragma once

// A lot of the functions are re-implementations from libcxx
// ref: https://github.com/llvm-mirror/libcxx

#include <cxx/__internal/integral_constant.h>

namespace cxx {

   /*===-------------------------------------------------------------------===*/
   // is_same, is_same_v

   template <class _Tp, class _Up>
   struct is_same : integral_constant<bool, __is_same(_Tp, _Up)> {};

   template <class _Tp, class _Up>
   inline constexpr bool is_same_v = __is_same(_Tp, _Up);

   template <class T, class U>
   concept __same_as_impl = cxx::is_same<T, U>::value;

   template <class T, class U>
   concept same_as = __same_as_impl<T, U> && __same_as_impl<U, T>;

   /*===-------------------------------------------------------------------===*/
   // is_constructible

   template <class _Tp, class... _Args>
   struct is_constructible : public integral_constant<bool, __is_constructible(_Tp, _Args...)> {};

   template <class _Tp, class... _Args>
   inline constexpr bool is_constructible_v = __is_constructible(_Tp, _Args...);

   /*===-------------------------------------------------------------------===*/
   // enable_if, always_false

   template <bool, class T = void>
   struct enable_if {};
   template <class T>
   struct enable_if<true, T> {
      typedef T type;
   };

   template <class... T>
   struct always_false : cxx::false_type {};

   /*===-------------------------------------------------------------------===*/
   // conditional

   template <bool B, class T, class F>
   struct conditional {
      typedef T type;
   };
   template <class T, class F>
   struct conditional<false, T, F> {
      typedef F type;
   };
   template <bool B, class T, class F>
   using conditional_t = typename conditional<B, T, F>::type;

   /*===-------------------------------------------------------------------===*/
   // is_base_of

   template <class B, class D>
   struct is_base_of : public integral_constant<bool, __is_base_of(B, D)> {};
   template <class B, class D>
   inline constexpr bool is_base_of_v = is_base_of<B, D>::value;

   /*===-------------------------------------------------------------------===*/
   // is_instance

   template <class, template <class...> class>
   struct is_instance : public false_type {};
   template <class T, template <class...> class U>
   struct is_instance<U<T>, U> : public true_type {};
   template <class T, template <class...> class U>
   inline constexpr bool is_instance_v = is_instance<T, U>::value;

   /*===-------------------------------------------------------------------===*/
   // is_class

   template <class T>
   struct is_class : public integral_constant<bool, __is_class(T)> {};
   template <class T>
   inline constexpr bool is_class_v = is_class<T>::value;

   /*===-------------------------------------------------------------------===*/
   // has_virtual_destructor

   template <class T>
   struct has_virtual_destructor : public integral_constant<bool, __has_virtual_destructor(T)> {};
   template <class T>
   inline constexpr bool has_virtual_destructor_v = has_virtual_destructor<T>::value;

   /*===-------------------------------------------------------------------===*/
   // remove_reference

   template <class _Tp>
   struct remove_reference {
      using type = __remove_reference_t(_Tp);
   };

   template <class _Tp>
   using remove_reference_t = __remove_reference_t(_Tp);

   /*===-------------------------------------------------------------------===*/
   // is_trivially_destructible

   template <class T>
   struct is_trivially_destructible
         : public integral_constant<bool, __is_trivially_destructible(T)> {};

   /*===-------------------------------------------------------------------===*/
   // is_array

   template <class T>
   struct is_array : integral_constant<bool, __is_array(T)> {};

   /*===-------------------------------------------------------------------===*/
   // remove_cv

   template <class T>
   struct remove_cv {
      using type = __remove_cv(T);
   };

   /*===-------------------------------------------------------------------===*/
   // remove_extent

   template <class _Tp>
   struct remove_extent {
      using type = __remove_extent(_Tp);
   };

   /*===-------------------------------------------------------------------===*/
   // add_pointer, add_pointer_t

   template <class _Tp>
   using __add_pointer_t = __add_pointer(_Tp);

   template <class _Tp>
   using add_pointer_t = __add_pointer_t<_Tp>;

   template <class _Tp>
   struct add_pointer {
      using type = __add_pointer_t<_Tp>;
   };

   /*===-------------------------------------------------------------------===*/
   // remove_pointer, remove_pointer_t

   template <class _Tp>
   struct remove_pointer {
      using type = __remove_pointer(_Tp);
   };

   template <class _Tp>
   using remove_pointer_t = __remove_pointer(_Tp);

   /*===-------------------------------------------------------------------===*/
   // is_function, is_function_v

   template <class _Tp>
   struct is_function : integral_constant<bool, __is_function(_Tp)> {};

   template <class _Tp>
   inline constexpr bool is_function_v = __is_function(_Tp);

   /*===-------------------------------------------------------------------===*/
   // is_member_function_pointer

   template <class _Tp>
   struct is_member_function_pointer : integral_constant<bool, __is_member_function_pointer(_Tp)> {
   };

   template <class _Tp>
   inline constexpr bool is_member_function_pointer_v = __is_member_function_pointer(_Tp);

   /*===-------------------------------------------------------------------===*/
   // is_convertible, is_convertible_v

   template <class _T1, class _T2>
   struct is_convertible : public integral_constant<bool, __is_convertible(_T1, _T2)> {};

   template <class _From, class _To>
   inline constexpr bool is_convertible_v = __is_convertible(_From, _To);

   /*===-------------------------------------------------------------------===*/
   // remove_cvref, remove_cvref_t

   template <class _Tp>
   struct remove_cvref {
      using type = __remove_cvref(_Tp);
   };

   template <class _Tp>
   using remove_cvref_t = typename remove_cvref<_Tp>::type;

   /*===-------------------------------------------------------------------===*/
   // type_identity

   template <class _Tp>
   struct type_identity {
      typedef _Tp type;
   };
   template <class _Tp>
   using type_identity_t = typename type_identity<_Tp>::type;

   /*===-------------------------------------------------------------------===*/
   // is_pointer, is_pointer_v

   template <class _Tp>
   struct is_pointer : integral_constant<bool, __is_pointer(_Tp)> {};

   template <class _Tp>
   inline constexpr bool is_pointer_v = __is_pointer(_Tp);

   /*===-------------------------------------------------------------------===*/
   // ref: https://en.cppreference.com/w/cpp/experimental/is_detected

   namespace internal {
      template <class Default, class AlwaysVoid, template <class...> class Op, class... Args>
      struct detector {
         using value_t = false_type;
         using type = Default;
      };

      template <class Default, template <class...> class Op, class... Args>
      struct detector<Default, void_t<Op<Args...>>, Op, Args...> {
         using value_t = true_type;
         using type = Op<Args...>;
      };
   } // namespace internal

   struct nonesuch {
      ~nonesuch() = delete;
      nonesuch(nonesuch const&) = delete;
      void operator=(nonesuch const&) = delete;
   };

   template <template <class...> class Op, class... Args>
   using is_detected = typename internal::detector<nonesuch, void, Op, Args...>::value_t;

   template <template <class...> class Op, class... Args>
   using detected_t = typename internal::detector<nonesuch, void, Op, Args...>::type;

   template <class Default, template <class...> class Op, class... Args>
   using detected_or = internal::detector<Default, void, Op, Args...>;

   template <class Expected, template <class...> class Op, class... Args>
   using is_detected_exact = is_same<Expected, detected_t<Op, Args...>>;

   template <class Expected, template <class...> class Op, class... Args>
   inline constexpr bool is_detected_exact_v = is_detected_exact<Expected, Op, Args...>::value;

   /*===-------------------------------------------------------------------===*/
   // is_type_complete

   /// @brief
   /// Determines if `T` is a complete type. Requires clang-13 or later.
   /// ref: https://devblogs.microsoft.com/oldnewthing/20190710-00/?p=102678
   template <typename T, typename G = decltype([]() {})>
   consteval bool is_type_complete() {
      return requires { typename void_t<decltype(sizeof(T))>; };
   }

   /*===-------------------------------------------------------------------===*/
   // decay, decay_t

   template <class T>
   struct decay {
   private:
      typedef typename cxx::remove_reference<T>::type U;

   public:
      typedef typename conditional<
            is_array<U>::value, typename add_pointer<typename remove_extent<U>::type>::type,
            typename conditional<is_function<U>::value, typename add_pointer<U>::type,
                                 typename remove_cv<U>::type>::type>::type type;
   };

   template <class _Tp>
   using decay_t = typename decay<_Tp>::type;

} // namespace cxx
