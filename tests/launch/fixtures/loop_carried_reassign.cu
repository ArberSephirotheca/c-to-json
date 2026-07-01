// Regression for the loop-carried const-binding bug (report.md: egs `init`).
//
// A var declared outside a loop and reassigned inside it holds its
// initialiser only on the first iteration: the write reaches the launch
// again via the back-edge. The forward [decl, launch) scan misses it
// because the write is *after* the launch in source order. Such a var
// must NOT surface as a const_binding.
//
//   - carried: declared outside the loop, reassigned in the body after the
//     launch -> loop-carried, must be DROPPED.
//   - stable:  declared outside the loop, never written -> KEEP.
//   - fresh:   re-declared every iteration inside the loop body, so it is
//     back to its initialiser at each launch even though it is written
//     later in the body -> KEEP.
__global__ void K(bool a, bool b, bool c) { (void)a; (void)b; (void)c; }

void host(int reps, bool flag) {
  bool carried = true;   // reassigned on the back-edge -> DROP
  bool stable = flag;    // never written -> KEEP
  int i = 0;
  do {
    bool fresh = true;   // re-declared each iteration -> KEEP
    K<<<1, 1>>>(carried, stable, fresh);
    fresh = false;       // written after the launch, but re-init next iter
    carried = false;     // reaches the launch on the next iteration
    i++;
  } while (i < reps);
}
