#pragma once
// Stub for BOOST_PP_REPEAT. warpsort-cuda uses this to generate
// switch-case specializations for RegisterIndexUtils<T, N> with
// N in [0, 32). Faial only needs parsing to succeed: the primary
// template still declares get/set, so calls remain parseable even
// without the generated specializations. Expand to nothing.
#define BOOST_PP_REPEAT(N, MACRO, DATA)
