// Shapes whose template argument used to be written twice -- once by the node
// dumper and once by the traverser walking into the same thing.

template <int N> struct Box {};
// A dependent expression argument, reached as a type rather than as a decl.
template <int N> using BoxN = Box<N + 1>;

template <class... Ts> struct Pack {};
// A pack argument on a specialisation the traverser walks into.
using TwoP = Pack<int, float>;
template <class... Ts> struct Holder { Pack<Ts...> p; };
template struct Holder<int, float>;

// A default argument, which the node dumper reaches on its own: nothing else
// walks it, so its contents have to come from there.
template <int N = 2 + 3> struct Defaulted {};
