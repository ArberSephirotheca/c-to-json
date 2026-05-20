// Repro for the small-struct constructor-inlining pattern (sw4ck).
// Launch args of the form `obj.field` where obj is constructed inline
// should resolve through the ctor's member-init-list back to the
// ctor's call args (or to literals for non-type template params).
template <int N>
struct Range {
  Range(int istart, int iend) : start(istart), end(iend), tpb(N) {}
  int start, end, tpb;
};

__global__ void K(int a, int b, int c) { (void)a; (void)b; (void)c; }

void host(int ifirst, int ilast) {
  Range<16> I(ifirst + 2, ilast - 1);
  dim3 tpb(I.tpb, 1, 1);
  K<<<1, tpb>>>(I.start, I.end, I.tpb);
}
