// feat.md: per-global `mutated` flag. A file-scope variable is `mutated:
// false` only when every reference to it is a provable pure read; any other
// use forces `mutated: true` (sound over-approximation).
unsigned int accumulated = 0;      // += -> mutated
unsigned int constant_like = 64;   // only read -> NOT mutated
const int const_global = 100;      // const -> NOT mutated
int counter = 0;                   // ++ -> mutated
int assigned = 1;                  // plain = -> mutated
int addr_escapes = 7;              // &x passed to a writing function -> mutated
int read_only = 9;                 // only read -> NOT mutated
int arr_written[4] = {1, 2, 3, 4}; // element written -> mutated
int arr_read[4] = {1, 2, 3, 4};    // element only read -> NOT mutated
struct P { int x, y; };
struct P pt_written = {0, 0};      // member written -> mutated (aggregate)
struct P pt_read = {1, 2};         // member only read -> NOT mutated
int only_sizeof = 5;               // sizeof operand (unevaluated) -> NOT mutated
int never_used = 11;               // no references at all -> NOT mutated
volatile int sensor = 0;           // volatile: may change externally -> mutated

void writes(int *p) { *p = 0; }
void reads(int x) { (void)x; }

void host(void) {
  int local_tmp = 0; // a function-local: must NOT carry the `mutated` flag
  local_tmp++;
  reads(local_tmp);
  accumulated += constant_like;
  counter++;
  assigned = read_only;
  writes(&addr_escapes);
  arr_written[0] = 1;
  pt_written.x = 3;
  reads(read_only);
  reads(arr_read[2]);
  reads(pt_read.y);
  reads(const_global);
  reads(sensor);
  reads((int)sizeof(only_sizeof));
}
