/* Every scope shape the field has to settle, each written twice where C++
 * offers two spellings, so the pair can be asserted to agree. */

/* Nested namespaces: one entry each. */
namespace A {
namespace B {
__device__ void deep(int n);
}
}
__device__ void A::B::deep(int n) { (void)n; }

/* Class scope inside a namespace, out of line within the braces. */
namespace N {
struct C {
  __device__ void m(int n);
};
__device__ void C::m(int n) { (void)n; }
}

/* An anonymous namespace has no name to contribute. The two blocks are one
 * namespace, so the declaration and the definition must agree on whatever
 * stands in for it. */
namespace {
__device__ void anon(int n);
}
namespace {
__device__ void anon(int n) { (void)n; }
}

/* extern "C" changes linkage, not the qualified name. A LinkageSpecDecl
 * must contribute nothing. */
extern "C" __device__ void plainc(int n) { (void)n; }

/* Two instantiations of one member function. They share a name and a
 * canonical type, so the template arguments are the only thing that can
 * keep them apart. */
template <class T>
struct Tpl {
  __device__ void f(int n) { (void)n; }
};
__device__ void use(Tpl<int> *a, Tpl<float> *b) {
  a->f(1);
  b->f(2);
}

/* Translation-unit scope: no enclosing named scope at all. */
__device__ void toplevel(int n) { (void)n; }

/* A function declared in a function body has no qualified name to speak
 * of, which is where clang's own printNestedNameSpecifier gives up. */
__device__ void host() { void localdecl(int); }
