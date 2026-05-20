// Negative cases for the assign-as-init pattern.
//   - V is assigned twice -> ambiguous, must be dropped.
//   - V is assigned inside a loop -> may fire many times, must be dropped.
//   - V is assigned after the launch in source order -> not in scope yet.
__global__ void K(int n) { (void)n; }

void host_multi_assign() {
  int X;
  X = 10;
  X = 20;
  K<<<1, X>>>(0);
}

void host_loop_assign() {
  int Y;
  for (int i = 0; i < 4; i++)
    Y = i;
  K<<<1, Y>>>(0);
}

void host_post_assign() {
  int Z;
  K<<<1, Z>>>(0);
  Z = 5;
}
