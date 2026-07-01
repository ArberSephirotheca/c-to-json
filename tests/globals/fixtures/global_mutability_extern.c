// feat-mutability-addendum.md: cross-translation-unit soundness. A global
// declared but not defined in this TU is owned (and may be written) by
// another TU, which a single-TU tool cannot rule out -> `mutated: true`,
// even when this TU only reads it.
extern int ext_read_only;   // declared, defined elsewhere -> mutated (cross-TU)
extern int ext_written;     // declared elsewhere and written here -> mutated
int defined_here = 5;       // defined here, read-only -> NOT mutated
static int static_ro = 7;   // internal linkage, defined here, read-only -> NOT mutated

extern int fwd;             // forward declaration...
int fwd = 9;                // ...definition in this TU, read-only -> NOT mutated

void reads(int x) { (void)x; }

void host(void) {
  reads(ext_read_only);
  ext_written = 1;
  reads(defined_here);
  reads(static_ro);
  reads(fwd);
}
