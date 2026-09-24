namespace ns { int g = 1; }
int file_g = 2;
template <unsigned N> struct StaticLog2 { static constexpr unsigned value = 1 + StaticLog2<N/2>::value; };
template <> struct StaticLog2<1> { static constexpr unsigned value = 0; };
struct S { static constexpr int value = 7; };
int f(int p) {
  int value = 0;
  static int sl = 3;
  for (int j = 0; j < S::value; j++) value += j;
  return value + p + sl + ns::g + file_g + (int)StaticLog2<8>::value;
}
