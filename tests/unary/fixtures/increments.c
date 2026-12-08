void f(int *y) {
  int i = 0;
  int a = i++;
  int b = ++i;
  int c = i--;
  int d = --i;
  int e = -i;
  y[a + b + c + d + e] = 0;
}
