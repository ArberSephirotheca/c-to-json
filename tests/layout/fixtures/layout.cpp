/* The request's own example. Read off the field types alone it is c at 0,
 * n at 1, d at 5 and 21 bytes in total; the ABI says 0, 4, 8 and 24. The
 * difference is padding, and nothing in the dump used to carry it. */
struct S { char c; int n; double d[2]; };
struct T { int a[4]; };

/* Where the two units part company: both fields sit inside one byte, so
 * only a bit offset can tell them apart. */
struct B { unsigned lo : 3; unsigned hi : 5; };

/* Every member at zero, and a size that is none of their sum. */
union U { char c; int n; double d; };

/* Padding the other way: packing removes what the natural layout would
 * insert, which a consumer computing from the types cannot guess either. */
#pragma pack(push, 1)
struct P { char c; int n; };
#pragma pack(pop)

/* An alignment asked for rather than derived, which drags the size with it. */
struct alignas(16) A { int x; };

/* No member at all, and still not zero bytes in C++. */
struct E {};

/* No fields anywhere and no size: nothing to say. */
struct Fwd;

/* The pattern has no layout -- the padding and the offsets follow the
 * argument -- while each specialisation has one of its own. Both are
 * instantiated below, by value so that the type must be complete. */
template <class X>
struct Tpl {
  X x;
  char c;
  struct Nested { X y; };
};

void use(Tpl<char> a, Tpl<double> b) { (void)a; (void)b; }
