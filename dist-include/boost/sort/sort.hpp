#pragma once
// Stub for boost/sort/sort.hpp. mmcsf-cuda's util.h calls
// boost::sort::sample_sort(begin, end, pred) — host-only utility code.
namespace boost {
namespace sort {

template <class It, class Pred>
void sample_sort(It, It, Pred);

template <class It>
void sample_sort(It, It);

}  // namespace sort
}  // namespace boost
