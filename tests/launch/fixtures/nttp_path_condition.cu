// Regression for the 1-inner SubstNonTypeTemplateParmExpr crash (cpy.cu).
//
// A launch guarded by a bool non-type template parameter, inside an
// instantiated function template, puts a SubstNonTypeTemplateParmExpr (the
// substituted `flag`) into the launch's path condition. The resolved-
// expression emitters walk that conjunct with an ad-hoc "attributes + child
// recursion" pass that, for this node, used to drop the synthetic
// NonTypeTemplateParmDecl child — emitting inner=[value] (1 item) instead of
// the required inner=[NonTypeTemplateParmDecl; value] (2 items) and crashing
// the consumer. The fix inlines the concrete replacement instead, so no
// SubstNonTypeTemplateParmExpr survives in the resolved output.

template <typename T>
__global__ void my_kernel(T * out, int n) { (void) out; (void) n; }

// The launch depends on the type parameter T (as in cpy.cu's
// `cpy_scalar_transpose<dst_t>`), so the primary template's launch is
// instantiation-dependent and skipped — only the concrete instantiations
// below emit LaunchParams, each with the bool NTTP `flag` in its path
// condition.
template <typename T, bool flag>
static void run(T * out, int n, int blocks) {
    if (flag) {
        my_kernel<T><<<blocks, 256>>>(out, n);
    }
}

// Force instantiation with both parameter values.
void driver(int * out, int n, int blocks) {
    run<int, true>(out, n, blocks);
    run<int, false>(out, n, blocks);
}
