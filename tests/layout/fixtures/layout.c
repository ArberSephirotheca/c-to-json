/* The same records in C, where they arrive as RecordDecl rather than
 * CXXRecordDecl and reach the layout by a different dispatch. The numbers
 * belong to the ABI, not to the language, so they are the same numbers. */
struct S { char c; int n; double d[2]; };
struct T { int a[4]; };
struct B { unsigned lo : 3; unsigned hi : 5; };
union U { char c; int n; double d; };
struct Fwd;

void use(struct S *s, struct T *t, struct B *b, union U *u) {
  (void)s; (void)t; (void)b; (void)u;
}
