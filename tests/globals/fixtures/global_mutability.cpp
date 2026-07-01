// feat.md: C++ reference/const-ref precision for the per-global `mutated`
// flag. A scalar bound to a const reference (e.g. `std::min(x, g)`) is still
// only read; a non-const reference may write it.
constexpr int kConstexpr = 5; // constexpr -> NOT mutated
int by_nonconst_ref = 1;      // bound to int& -> mutated
int by_const_ref = 2;         // bound to const int& -> NOT mutated
int min_arg = 8;              // bound to a template const T& -> NOT mutated
int by_value = 3;             // passed by value -> NOT mutated
int ctor_const_ref = 4;       // bound to a constructor's const int& -> NOT mutated

template <class T> const T &my_min(const T &a, const T &b) {
  return a < b ? a : b;
}
void mutate(int &r) { r = 0; }
void observe(const int &r) { (void)r; }
void value(int v) { (void)v; }
struct Wrap {
  Wrap(const int &r) { (void)r; }
};

void host() {
  mutate(by_nonconst_ref);
  observe(by_const_ref);
  value(my_min(min_arg, 1000));
  value(by_value);
  Wrap w(ctor_const_ref);
  (void)w;
  (void)kConstexpr;
}
