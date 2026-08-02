/* An anonymous tag named only by the typedef. The record that carries the
   fields has no DeclName, yet clang spells it `Buf` everywhere else in the
   dump: in every spelling of its type, and in its implicit members where the
   language has them. */
typedef struct { int a[256]; } Buf;

/* Tag and typedef agree. Named the ordinary way, through DeclName. */
typedef struct Tagged { int b; } Tagged;

/* No name anywhere: the typedef fallback has nothing to return. */
struct { int c; } anon_var;

void use(Buf *p, Tagged *q) {
  p->a[0] = 1;
  q->b = 2;
  anon_var.c = 3;
}
