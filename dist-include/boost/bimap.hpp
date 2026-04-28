#pragma once
#include <cstddef>

namespace boost {

template <class L, class R>
struct bimap {
    struct value_type {
        L first;
        R second;
        value_type();
        value_type(const L&, const R&);
    };
    struct left_map {
        struct iterator {
            value_type* operator->();
            value_type& operator*();
            iterator& operator++();
            bool operator!=(const iterator&) const;
            bool operator==(const iterator&) const;
            struct {
                L first;
                R second;
            } pair;
        };
        iterator find(const L&);
        iterator begin();
        iterator end();
    };
    struct right_map {
        struct iterator {
            value_type* operator->();
            value_type& operator*();
            iterator& operator++();
            bool operator!=(const iterator&) const;
            bool operator==(const iterator&) const;
            struct {
                R first;
                L second;
            } pair;
        };
        iterator find(const R&);
        iterator begin();
        iterator end();
    };
    left_map left;
    right_map right;
    void insert(const value_type&);
    size_t size() const;
};

} // namespace boost
