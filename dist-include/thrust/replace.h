#pragma once
#include <thrust/execution_policy.h>
#include <thrust/functional.h>

namespace thrust {
  template <class It, class T> void replace(It first, It last, const T& old_v, const T& new_v);
  template <class It, class Pred, class T> void replace_if(It first, It last, Pred p, const T& new_v);
  template <class It, class It2, class Pred, class T>
  void replace_if(It first, It last, It2 stencil, Pred p, const T& new_v);
  template <class Pol, class It, class T>
  void replace(const Pol&, It first, It last, const T& old_v, const T& new_v);
  template <class Pol, class It, class Pred, class T>
  void replace_if(const Pol&, It first, It last, Pred p, const T& new_v);
  template <class Pol, class It, class It2, class Pred, class T>
  void replace_if(const Pol&, It first, It last, It2 stencil, Pred p, const T& new_v);
  template <class It1, class It2, class T>
  It2 replace_copy(It1 first, It1 last, It2 result, const T& old_v, const T& new_v);
  template <class It1, class It2, class Pred, class T>
  It2 replace_copy_if(It1 first, It1 last, It2 result, Pred, const T& new_v);
}
