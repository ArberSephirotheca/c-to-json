/* Every shape the structured template arguments have to carry. Each record
 * holds exactly one field, named after the record, so a test can find it
 * without going through the name under test. */

template <class T> struct Res { T *Res_f; };

/* One argument of each kind a consumer has to tell apart -- a type, an
 * integral, a template -- and a fourth left to its default. */
template <class T, int N, template <class> class P, class D = long>
struct Acc {
  struct In { T *Acc_In; };
  void m(int n) { (void)n; }
  T *Acc_f;
};

/* The same type under two spellings, one writing the defaulted argument and
 * one leaving it out. They print differently and name one specialisation. */
using Written = Acc<float, 1, Res, long>;
using Elided = Acc<float, 1, Res>;
void use_written(Written *a) { a->m(1); }
void use_elided(Elided *b) { b->m(2); }

/* The same specialisation reached by a value parameter under four
 * spellings -- through an alias template, written, elided, and through a
 * typedef. A pointer to it beside them, which names no specialisation: the
 * type spelled there is the pointer. */
template <class T, int N, template <class> class P>
using Alias = Acc<T, N, P, long>;
void by_alias(Alias<float, 1, Res> a) { a.m(1); }
void by_written(Acc<float, 1, Res, long> b) { b.m(1); }
void by_elided(Acc<float, 1, Res> c) { c.m(1); }
void by_typedef(Elided d) { d.m(1); }
void by_pointer(Acc<float, 1, Res> *e) { e->m(1); }

/* The other places a type appears: a field, a variable, a return. */
struct Holder { Acc<float, 1, Res> Holder_h; };
Acc<float, 1, Res> returns_one();
void has_local() {
  Acc<float, 1, Res> v;
  (void)v;
}

/* A specialisation in a namespace, so the type carries the scopes its
 * declaration carries. */
namespace ns {
template <class T> struct Q { T *ns_Q; };
}
void by_scoped(ns::Q<int> f) { f.ns_Q[0] = 1; }

/* Inside a template pattern the type is dependent: no specialisation
 * exists to report, and nothing is written. */
template <class T> void dependent(Acc<T, 1, Res> p);

/* Two instantiations of one member class: they share every name they
 * contain, so the arguments are the only thing keeping them apart. A
 * component carrying arguments is followed by one that carries none, which
 * is the case that breaks a consumer cutting the printed qualifier at the
 * first '<'. */
template <class T>
struct Tpl {
  struct In { T *Tpl_In; };
};
void use_tpl(Tpl<int>::In *a, Tpl<float>::In *b) {
  a->Tpl_In[0] = 1;
  b->Tpl_In[0] = 1.0f;
}

/* A non-type argument naming a declaration. */
int g;
template <int *P> struct Ptr { int Ptr_f; };
void use_ptr(Ptr<&g> *p) { p->Ptr_f = 1; }

/* A pack, which clang reports as one argument holding the elements. */
template <class... Ts> struct Pack { int Pack_f; };
void use_pack(Pack<int, float> *p) { p->Pack_f = 1; }

/* A function template, whose specialisation has always reported its
 * arguments: the record's list has to arrive in the same shape. */
template <class T> void fn(T *p) { (void)p; }
void use_fn(int *p) { fn(p); }

/* A scope with no arguments at all, and one nested inside another. */
namespace ns {
struct Plain { int Plain_f; };
namespace deeper {
struct Deep { int Deep_f; };
}
}
void use_plain(ns::Plain *p, ns::deeper::Deep *q) {
  p->Plain_f = 1;
  q->Deep_f = 1;
}
