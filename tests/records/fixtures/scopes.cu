/* Every scope shape a record's qualifier has to settle. Each record holds
 * exactly one field, named after the record, so a test can find it without
 * going through the name under test; and each is used from a parameter, so
 * the qualifier can be checked against the type spelling clang chooses for
 * the same record elsewhere in the dump. */

/* Two records that differ only in their namespace: the case that collides
 * when a consumer keys on the unqualified name alone. */
namespace a { struct S { int *a_S; }; }
namespace b { struct S { int *b_S; }; }

/* A member class declared in the braces and defined out of line. The
 * definition sits at the top level of the dump while belonging to Outer,
 * so the lexical nesting and the semantic scope disagree -- the case that
 * cannot be reconstructed by descending the tree. */
struct Outer {
  struct Inner;
  int *Outer_r;
};
struct Outer::Inner { int *Outer_Inner; };

/* Two instantiations of one member class. They share a name, so the
 * template arguments are the only thing that can keep them apart. */
template <class T>
struct Tpl {
  struct In { T *Tpl_In; };
};

/* An anonymous namespace has no spelling a type name could mention: clang
 * writes the type of Hidden as `Hidden`, so the key has to be `Hidden` too. */
namespace {
struct Hidden { int *Hidden_h; };
}

/* An inline namespace is transparent, and clang writes the type as
 * `inl::Ver`. The redundant component has to go the same way. */
namespace inl {
inline namespace v1 {
struct Ver { int *inl_Ver; };
}
}

/* Nested namespaces give one entry each. */
namespace A { namespace B { struct Deep { int *A_B_Deep; }; } }

/* Translation-unit scope: no enclosing named scope at all. */
struct Top { int *Top_t; };

/* A record declared in a function body is where clang's own
 * printNestedNameSpecifier gives up. A record nested inside one keeps the
 * local class, which a type name does mention, and stops there: the type is
 * written `Nested::Deeper`, never `host()::Nested::Deeper`. */
__device__ void host() {
  struct Local { int *Local_l; };
  Local v;
  (void)v;

  struct Nested {
    struct Deeper { int *Nested_Deeper; };
  };
  Nested::Deeper w;
  (void)w;
}

__global__ void k(a::S *p0, b::S *p1, Outer *p2, Outer::Inner *p3,
                  Tpl<int>::In *p4, Tpl<float>::In *p5, Hidden *p6,
                  A::B::Deep *p7, Top *p8, inl::Ver *p9) {
  p0->a_S[0] = 1;
  p1->b_S[0] = 1;
  p2->Outer_r[0] = 1;
  p3->Outer_Inner[0] = 1;
  p4->Tpl_In[0] = 1;
  p5->Tpl_In[0] = 1.0f;
  p6->Hidden_h[0] = 1;
  p7->A_B_Deep[0] = 1;
  p8->Top_t[0] = 1;
  p9->inl_Ver[0] = 1;
}
