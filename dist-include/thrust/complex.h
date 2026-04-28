#pragma once

namespace thrust {
  template <class T> struct complex {
    complex();
    complex(const T& re);
    complex(const T& re, const T& im);
    T real() const;
    T imag() const;
    void real(T);
    void imag(T);
    complex& operator+=(const complex&);
    complex& operator-=(const complex&);
    complex& operator*=(const complex&);
    complex& operator/=(const complex&);
  };

  template <class T> complex<T> operator+(const complex<T>&, const complex<T>&);
  template <class T> complex<T> operator-(const complex<T>&, const complex<T>&);
  template <class T> complex<T> operator*(const complex<T>&, const complex<T>&);
  template <class T> complex<T> operator/(const complex<T>&, const complex<T>&);

  template <class T> T abs(const complex<T>&);
  template <class T> T arg(const complex<T>&);
  template <class T> T norm(const complex<T>&);
  template <class T> complex<T> conj(const complex<T>&);
}
