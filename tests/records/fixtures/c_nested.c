/* One text, two languages, two answers -- which is the point of taking the
   scopes from clang's DeclContext rather than from the shape of the dump.

   C has no class scope: Inner is declared at file scope and `struct Inner`
   names it from anywhere, so its semantic context is the translation unit
   and its key stays `Inner`, matching the type spelling. C++ scopes it to
   Outer, where the spelling is `Outer::Inner` and the key must follow. */
struct Outer {
  struct Inner { int *q; } i;
  int *r;
};

void use(struct Outer *o) {
  o->i.q[0] = 1;
  o->r[0] = 2;
}
