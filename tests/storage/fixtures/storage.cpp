// Every shape whose storage the dump used to be silent about.

struct S {
  int a[256];
  // An instance method, and one that never mentions its object: the two must
  // not be told apart by whether a body happens to contain `this`.
  void inst(int i) { a[i] = 1; }
  void unused_this(int *p, int i) { p[i] = 3; }
  // Static, and with the same printed type as unused_this -- the implicit
  // object parameter is not part of a member function's type.
  static void stat(int *p, int i) { p[i] = 2; }
  // Declared static here, defined below without repeating the keyword.
  static void outofline(int *p);
  // Static by language rule, with nothing written.
  void *operator new(unsigned long n);
};

void S::outofline(int *p) { p[0] = 4; }

static void sfun(int x) { (void)x; }
void nfun(int x) { (void)x; }

void holder() {
  static int cache = 0;
  int local = 0;
  (void)cache;
  (void)local;
}

extern int elsewhere;
