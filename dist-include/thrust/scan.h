#pragma once

namespace thrust {
  template <class It, class OutIt> OutIt inclusive_scan(It first, It last, OutIt result);
  template <class It, class OutIt, class Op> OutIt inclusive_scan(It first, It last, OutIt result, Op op);
  template <class It, class OutIt> OutIt exclusive_scan(It first, It last, OutIt result);
  template <class It, class OutIt, class T> OutIt exclusive_scan(It first, It last, OutIt result, T init);
}
