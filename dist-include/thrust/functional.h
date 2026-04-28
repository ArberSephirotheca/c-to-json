#pragma once

namespace thrust {
  template <class T> struct plus      { T operator()(const T&, const T&) const; };
  template <class T> struct minus     { T operator()(const T&, const T&) const; };
  template <class T> struct multiplies{ T operator()(const T&, const T&) const; };
  template <class T> struct divides   { T operator()(const T&, const T&) const; };
  template <class T> struct modulus   { T operator()(const T&, const T&) const; };
  template <class T> struct negate    { T operator()(const T&) const; };
  template <class T> struct equal_to  { bool operator()(const T&, const T&) const; };
  template <class T> struct not_equal_to { bool operator()(const T&, const T&) const; };
  template <class T> struct less      { bool operator()(const T&, const T&) const; };
  template <class T> struct greater   { bool operator()(const T&, const T&) const; };
  template <class T> struct minimum   { T operator()(const T&, const T&) const; };
  template <class T> struct maximum   { T operator()(const T&, const T&) const; };
  template <class T> struct identity  { T operator()(const T&) const; };
}
