// Exercises one instance of each cast node type c-to-json is asked to
// annotate, plus the cast kinds a consumer most needs to tell apart:
// reinterpretations (BitCast) against value conversions (IntegralCast), and
// transparent structural nodes (LValueToRValue, NoOp, the decay kinds)
// against real conversions.
struct B { int b; };
struct D : B { int d; };

void sink(int);
int arr[4];

void f(int *p, float fl, double db, B *bp) {
  int narrowed = fl;                 // ImplicitCastExpr FloatingToIntegral
  float widened = narrowed;          // ImplicitCastExpr IntegralToFloating
  bool truthy = narrowed;            // ImplicitCastExpr IntegralToBoolean
  long promoted = narrowed;          // ImplicitCastExpr IntegralCast
  sink(narrowed);                    // ImplicitCastExpr LValueToRValue
  int *decayed = arr;                // ImplicitCastExpr ArrayToPointerDecay
  void (*fnptr)(int) = sink;         // ImplicitCastExpr FunctionToPointerDecay

  char *punned = (char *)p;                       // CStyleCastExpr BitCast
  int truncated = static_cast<int>(db);           // CXXStaticCastExpr
  int functional = int(fl);                       // CXXFunctionalCastExpr
  long *reinterpreted = reinterpret_cast<long *>(p);  // CXXReinterpretCastExpr
  int *unconsted = const_cast<int *>((const int *)p); // CXXConstCastExpr
  D *downcast = static_cast<D *>(bp);             // CXXStaticCastExpr BaseToDerived

  (void)narrowed; (void)widened; (void)truthy; (void)promoted;
  (void)decayed; (void)fnptr; (void)punned; (void)truncated;
  (void)functional; (void)reinterpreted; (void)unconsted; (void)downcast;
}
