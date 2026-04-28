#pragma once
#include <thrust/tuple.h>

namespace thrust {
  template <class TupleType>
  struct zip_iterator {
    zip_iterator();
    explicit zip_iterator(const TupleType&);
    TupleType operator*() const;
    zip_iterator& operator++();
    zip_iterator operator+(int) const;
  };
  template <class TupleType>
  zip_iterator<TupleType> make_zip_iterator(const TupleType&);
}
