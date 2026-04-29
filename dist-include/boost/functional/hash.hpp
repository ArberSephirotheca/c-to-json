#pragma once
#include <cstddef>
// Stub for boost/functional/hash.hpp. mmcsf-cuda's util.h uses
// boost::hash<T> as the third template argument to std::unordered_map.
namespace boost {
template <class T>
struct hash {
    size_t operator()(const T&) const noexcept;
};
}  // namespace boost
