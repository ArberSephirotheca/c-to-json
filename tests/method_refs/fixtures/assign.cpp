struct Implicit { int a; };

struct Defaulted {
  int a;
  Defaulted &operator=(const Defaulted &) = default;
};

struct User {
  int a;
  User &operator=(const User &o) { a = o.a + 1; return *this; }
  int get() const { return a; }
  operator int() const { return a; }
};

void f(Implicit &i, const Implicit &j, Defaulted &d, const Defaulted &e,
       User &u, const User &v) {
  i = j;
  d = e;
  u = v;
  i.operator=(j);
  d.operator=(e);
  u.operator=(v);
  int x = u.get();
  int y = u;
}
