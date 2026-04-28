#pragma once

namespace thrust {
  template <class... Ts> struct tuple {
    tuple();
    tuple(const Ts&...);
  };
  template <class... Ts> tuple<Ts...> make_tuple(const Ts&...);
  template <size_t I, class... Ts> auto get(const tuple<Ts...>&) -> int;
  template <size_t I, class T> struct tuple_element;
  template <size_t I, class... Ts> struct tuple_element<I, tuple<Ts...>>;
  template <class T> struct tuple_size;
  template <class... Ts> struct tuple_size<tuple<Ts...>> {
    static constexpr size_t value = sizeof...(Ts);
  };

  template <class T1, class T2> struct pair {
    T1 first;
    T2 second;
    pair();
    pair(const T1&, const T2&);
  };
  template <class T1, class T2> pair<T1, T2> make_pair(const T1&, const T2&);
  template <class... Ts> tuple<Ts&...> tie(Ts&... args);
}
