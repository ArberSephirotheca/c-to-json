#pragma once

namespace thrust {
  template <class It, class Gen> void generate(It first, It last, Gen gen);
  template <class It, class Gen> void generate_n(It first, size_t n, Gen gen);
}
