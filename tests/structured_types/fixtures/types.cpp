// Every shape the structured-type emitter has a rule for, in one file.

typedef unsigned *uptr;

struct Plain {
  int n;
};

enum Colour { Red, Green };

// Declared here, defined below: the type built from this declaration is the
// one a consumer has to follow to the definition.
struct Late;

template <unsigned ipk>
struct Key {
  unsigned data[ipk];
  unsigned get(const Key &o) const { return o.data[0] + data[0]; }
};

template <typename T>
struct Holder {
  T item;
  T *ptr;
  const T &ref;
};

struct Late {
  int m;
};

template <unsigned ipk>
void pattern(unsigned *mem) {
  Key<ipk> *key = (Key<ipk> *)mem;
  (void)key;
}

void uses(Late *late, Plain &plain, const Plain &cplain, Colour c,
          const unsigned cu, uptr u, int fixed[4], int *const cp) {
  Key<2U> *key = nullptr;
  Plain **pp = nullptr;
  (void)late; (void)plain; (void)cplain; (void)c; (void)cu; (void)u;
  (void)fixed; (void)cp; (void)key; (void)pp;
}

template void pattern<2U>(unsigned *);
