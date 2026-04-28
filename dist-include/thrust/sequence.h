#pragma once

namespace thrust {
  template <class It> void sequence(It first, It last);
  template <class It, class T> void sequence(It first, It last, T init);
  template <class It, class T> void sequence(It first, It last, T init, T step);
}
