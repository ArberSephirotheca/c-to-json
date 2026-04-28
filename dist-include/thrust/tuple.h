#pragma once
#include <thrust/pair.h>

namespace thrust {
  template <class... Ts> struct tuple {
    __host__ __device__ tuple();
    __host__ __device__ tuple(const Ts&...);
    template <class... Us> __host__ __device__ tuple& operator=(const tuple<Us...>&);
    /* Real thrust::tuple is assignable from thrust::pair (rowwiseMoments-
     * cuda's `thrust::tie(m1, m2) = pair<...>`). */
    template <class U1, class U2> __host__ __device__ tuple& operator=(const pair<U1, U2>&);
  };
  template <class... Ts> __host__ __device__ tuple<Ts...> make_tuple(const Ts&...);
  template <size_t I, class T> struct tuple_element;
  /* Recursive specialization so users (e.g. rotary-cuda) can probe the
   * nth type of a thrust::tuple<...>. */
  template <size_t I, class Head, class... Tail>
  struct tuple_element<I, tuple<Head, Tail...>>
    : tuple_element<I-1, tuple<Tail...>> {};
  template <class Head, class... Tail>
  struct tuple_element<0, tuple<Head, Tail...>> { using type = Head; };
  template <size_t I, class... Ts>
  __host__ __device__ typename tuple_element<I, tuple<Ts...>>::type& get(tuple<Ts...>&);
  template <size_t I, class... Ts>
  __host__ __device__ const typename tuple_element<I, tuple<Ts...>>::type& get(const tuple<Ts...>&);
  template <class T> struct tuple_size;
  template <class... Ts> struct tuple_size<tuple<Ts...>> {
    static constexpr size_t value = sizeof...(Ts);
  };

  /* pair is defined in <thrust/pair.h>, included above. */
  template <class... Ts> __host__ __device__ tuple<Ts&...> tie(Ts&... args);
}
