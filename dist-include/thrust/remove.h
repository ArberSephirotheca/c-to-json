#pragma once
#include <thrust/execution_policy.h>
#include <thrust/functional.h>

namespace thrust {
  template <class It, class T> It remove(It first, It last, const T& value);
  template <class It, class Pred> It remove_if(It first, It last, Pred);
  template <class It, class It2, class Pred>
  It remove_if(It first, It last, It2 stencil, Pred);
  template <class Pol, class It, class T>
  It remove(const Pol&, It first, It last, const T& value);
  template <class Pol, class It, class Pred>
  It remove_if(const Pol&, It first, It last, Pred);
  template <class Pol, class It, class It2, class Pred>
  It remove_if(const Pol&, It first, It last, It2 stencil, Pred);
  template <class It1, class It2, class T>
  It2 remove_copy(It1, It1, It2, const T&);
  template <class It1, class It2, class Pred>
  It2 remove_copy_if(It1, It1, It2, Pred);
}
