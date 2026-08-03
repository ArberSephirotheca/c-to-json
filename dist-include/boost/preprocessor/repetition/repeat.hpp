#pragma once
// BOOST_PP_REPEAT, for counts up to 32 and the three nesting levels boost's
// own header supports.
//
// This was a stub that expanded to nothing, on the reasoning that faial only
// needs parsing to succeed. Parsing did succeed, and emptied the dump: in
// warpsort-cuda's RegisterUtils.cuh every definition of RegisterIndexUtils is
// generated here -- the outer use makes thirty-two partial specialisations,
// the inner ones make each specialisation's switch arms -- while all that is
// written by hand is a primary template whose get and set have no body. A
// call to RegisterIndexUtils<float, 2>::set then reached a declaration that
// nothing in the dump defined.
//
// Three things this has to get right, each forced by the nesting:
//
// 1. BPP_CAT is two-step. The inner use passes the count as
//    IMPL_REGISTER_ARRAY's parameter rather than as a literal, and a
//    single-step ## would paste the parameter's name instead of its value.
//
// 2. BOOST_PP_REPEAT is object-like, expanding to the name of the chain that
//    does the work. A macro is not expanded again inside its own expansion,
//    so a function-like BOOST_PP_REPEAT would leave the inner use standing as
//    literal tokens -- a call to an undeclared function, which is worse than
//    the stub was. Written this way the invocation's closing paren comes from
//    the source, and what a function-like invocation paints is the
//    intersection of the name's and the paren's hide sets: everything the
//    outer expansion painted drops out, leaving only the chain's own name.
//    Boost's own header is object-like for this reason.
//
// 3. One chain per nesting level, since a level's chain is painted within
//    itself, and BOOST_PP_REPEAT picks the first level not already in use.
//    BPP_FREEn probes a level by calling it: an available level expands to
//    BPP_MARK, a painted one stays as its own name, and pasting either onto
//    BPP_CHK_ gives 1 or 0.
//
// The macro receives (z, n, data) as boost's does, with ~ for z: a consumer
// that uses z to re-enter at a known level is not supported, and no bundled
// code does. A count above 32, or a fourth nesting level, reaches an
// undefined name and fails to parse -- the loud version of what this file
// used to do quietly.

// Two-step concatenation, so the operands are expanded before they are pasted.
#define BPP_CAT(a, b) BPP_CAT_I(a, b)
#define BPP_CAT_I(a, b) a##b

// The level probe. BPP_MARK is deliberately not a macro: it survives argument
// expansion as a plain token, which is what BPP_CHK_ tests for.
#define BPP_PROBE(z, n, d) BPP_MARK
#define BPP_CHK(x) BPP_CAT(BPP_CHK_, x)
#define BPP_CHK_BPP_MARK 1
#define BPP_CHK_BPP_REP1(n, m, d) 0
#define BPP_CHK_BPP_REP2(n, m, d) 0
#define BPP_CHK_BPP_REP3(n, m, d) 0
#define BPP_FREE1 BPP_CHK(BPP_REP1(1, BPP_PROBE, ~))
#define BPP_FREE2 BPP_CHK(BPP_REP2(1, BPP_PROBE, ~))

// The first level not already in use: 1x -> level 1, 01 -> level 2,
// 00 -> level 3.
#define BPP_SEL(f1, f2) BPP_SEL_I(f1, f2)
#define BPP_SEL_I(f1, f2) BPP_REP_S##f1##f2
#define BPP_REP_S11 BPP_REP1
#define BPP_REP_S10 BPP_REP1
#define BPP_REP_S01 BPP_REP2
#define BPP_REP_S00 BPP_REP3

#define BOOST_PP_REPEAT BPP_SEL(BPP_FREE1, BPP_FREE2)

#define BPP_REP1(n, m, d) BPP_CAT(BPP_L1_, n)(m, d)
#define BPP_REP2(n, m, d) BPP_CAT(BPP_L2_, n)(m, d)
#define BPP_REP3(n, m, d) BPP_CAT(BPP_L3_, n)(m, d)

// Level 1.
#define BPP_L1_0(m, d)
#define BPP_L1_1(m, d) BPP_L1_0(m, d) m(~, 0, d)
#define BPP_L1_2(m, d) BPP_L1_1(m, d) m(~, 1, d)
#define BPP_L1_3(m, d) BPP_L1_2(m, d) m(~, 2, d)
#define BPP_L1_4(m, d) BPP_L1_3(m, d) m(~, 3, d)
#define BPP_L1_5(m, d) BPP_L1_4(m, d) m(~, 4, d)
#define BPP_L1_6(m, d) BPP_L1_5(m, d) m(~, 5, d)
#define BPP_L1_7(m, d) BPP_L1_6(m, d) m(~, 6, d)
#define BPP_L1_8(m, d) BPP_L1_7(m, d) m(~, 7, d)
#define BPP_L1_9(m, d) BPP_L1_8(m, d) m(~, 8, d)
#define BPP_L1_10(m, d) BPP_L1_9(m, d) m(~, 9, d)
#define BPP_L1_11(m, d) BPP_L1_10(m, d) m(~, 10, d)
#define BPP_L1_12(m, d) BPP_L1_11(m, d) m(~, 11, d)
#define BPP_L1_13(m, d) BPP_L1_12(m, d) m(~, 12, d)
#define BPP_L1_14(m, d) BPP_L1_13(m, d) m(~, 13, d)
#define BPP_L1_15(m, d) BPP_L1_14(m, d) m(~, 14, d)
#define BPP_L1_16(m, d) BPP_L1_15(m, d) m(~, 15, d)
#define BPP_L1_17(m, d) BPP_L1_16(m, d) m(~, 16, d)
#define BPP_L1_18(m, d) BPP_L1_17(m, d) m(~, 17, d)
#define BPP_L1_19(m, d) BPP_L1_18(m, d) m(~, 18, d)
#define BPP_L1_20(m, d) BPP_L1_19(m, d) m(~, 19, d)
#define BPP_L1_21(m, d) BPP_L1_20(m, d) m(~, 20, d)
#define BPP_L1_22(m, d) BPP_L1_21(m, d) m(~, 21, d)
#define BPP_L1_23(m, d) BPP_L1_22(m, d) m(~, 22, d)
#define BPP_L1_24(m, d) BPP_L1_23(m, d) m(~, 23, d)
#define BPP_L1_25(m, d) BPP_L1_24(m, d) m(~, 24, d)
#define BPP_L1_26(m, d) BPP_L1_25(m, d) m(~, 25, d)
#define BPP_L1_27(m, d) BPP_L1_26(m, d) m(~, 26, d)
#define BPP_L1_28(m, d) BPP_L1_27(m, d) m(~, 27, d)
#define BPP_L1_29(m, d) BPP_L1_28(m, d) m(~, 28, d)
#define BPP_L1_30(m, d) BPP_L1_29(m, d) m(~, 29, d)
#define BPP_L1_31(m, d) BPP_L1_30(m, d) m(~, 30, d)
#define BPP_L1_32(m, d) BPP_L1_31(m, d) m(~, 31, d)

// Level 2.
#define BPP_L2_0(m, d)
#define BPP_L2_1(m, d) BPP_L2_0(m, d) m(~, 0, d)
#define BPP_L2_2(m, d) BPP_L2_1(m, d) m(~, 1, d)
#define BPP_L2_3(m, d) BPP_L2_2(m, d) m(~, 2, d)
#define BPP_L2_4(m, d) BPP_L2_3(m, d) m(~, 3, d)
#define BPP_L2_5(m, d) BPP_L2_4(m, d) m(~, 4, d)
#define BPP_L2_6(m, d) BPP_L2_5(m, d) m(~, 5, d)
#define BPP_L2_7(m, d) BPP_L2_6(m, d) m(~, 6, d)
#define BPP_L2_8(m, d) BPP_L2_7(m, d) m(~, 7, d)
#define BPP_L2_9(m, d) BPP_L2_8(m, d) m(~, 8, d)
#define BPP_L2_10(m, d) BPP_L2_9(m, d) m(~, 9, d)
#define BPP_L2_11(m, d) BPP_L2_10(m, d) m(~, 10, d)
#define BPP_L2_12(m, d) BPP_L2_11(m, d) m(~, 11, d)
#define BPP_L2_13(m, d) BPP_L2_12(m, d) m(~, 12, d)
#define BPP_L2_14(m, d) BPP_L2_13(m, d) m(~, 13, d)
#define BPP_L2_15(m, d) BPP_L2_14(m, d) m(~, 14, d)
#define BPP_L2_16(m, d) BPP_L2_15(m, d) m(~, 15, d)
#define BPP_L2_17(m, d) BPP_L2_16(m, d) m(~, 16, d)
#define BPP_L2_18(m, d) BPP_L2_17(m, d) m(~, 17, d)
#define BPP_L2_19(m, d) BPP_L2_18(m, d) m(~, 18, d)
#define BPP_L2_20(m, d) BPP_L2_19(m, d) m(~, 19, d)
#define BPP_L2_21(m, d) BPP_L2_20(m, d) m(~, 20, d)
#define BPP_L2_22(m, d) BPP_L2_21(m, d) m(~, 21, d)
#define BPP_L2_23(m, d) BPP_L2_22(m, d) m(~, 22, d)
#define BPP_L2_24(m, d) BPP_L2_23(m, d) m(~, 23, d)
#define BPP_L2_25(m, d) BPP_L2_24(m, d) m(~, 24, d)
#define BPP_L2_26(m, d) BPP_L2_25(m, d) m(~, 25, d)
#define BPP_L2_27(m, d) BPP_L2_26(m, d) m(~, 26, d)
#define BPP_L2_28(m, d) BPP_L2_27(m, d) m(~, 27, d)
#define BPP_L2_29(m, d) BPP_L2_28(m, d) m(~, 28, d)
#define BPP_L2_30(m, d) BPP_L2_29(m, d) m(~, 29, d)
#define BPP_L2_31(m, d) BPP_L2_30(m, d) m(~, 30, d)
#define BPP_L2_32(m, d) BPP_L2_31(m, d) m(~, 31, d)

// Level 3.
#define BPP_L3_0(m, d)
#define BPP_L3_1(m, d) BPP_L3_0(m, d) m(~, 0, d)
#define BPP_L3_2(m, d) BPP_L3_1(m, d) m(~, 1, d)
#define BPP_L3_3(m, d) BPP_L3_2(m, d) m(~, 2, d)
#define BPP_L3_4(m, d) BPP_L3_3(m, d) m(~, 3, d)
#define BPP_L3_5(m, d) BPP_L3_4(m, d) m(~, 4, d)
#define BPP_L3_6(m, d) BPP_L3_5(m, d) m(~, 5, d)
#define BPP_L3_7(m, d) BPP_L3_6(m, d) m(~, 6, d)
#define BPP_L3_8(m, d) BPP_L3_7(m, d) m(~, 7, d)
#define BPP_L3_9(m, d) BPP_L3_8(m, d) m(~, 8, d)
#define BPP_L3_10(m, d) BPP_L3_9(m, d) m(~, 9, d)
#define BPP_L3_11(m, d) BPP_L3_10(m, d) m(~, 10, d)
#define BPP_L3_12(m, d) BPP_L3_11(m, d) m(~, 11, d)
#define BPP_L3_13(m, d) BPP_L3_12(m, d) m(~, 12, d)
#define BPP_L3_14(m, d) BPP_L3_13(m, d) m(~, 13, d)
#define BPP_L3_15(m, d) BPP_L3_14(m, d) m(~, 14, d)
#define BPP_L3_16(m, d) BPP_L3_15(m, d) m(~, 15, d)
#define BPP_L3_17(m, d) BPP_L3_16(m, d) m(~, 16, d)
#define BPP_L3_18(m, d) BPP_L3_17(m, d) m(~, 17, d)
#define BPP_L3_19(m, d) BPP_L3_18(m, d) m(~, 18, d)
#define BPP_L3_20(m, d) BPP_L3_19(m, d) m(~, 19, d)
#define BPP_L3_21(m, d) BPP_L3_20(m, d) m(~, 20, d)
#define BPP_L3_22(m, d) BPP_L3_21(m, d) m(~, 21, d)
#define BPP_L3_23(m, d) BPP_L3_22(m, d) m(~, 22, d)
#define BPP_L3_24(m, d) BPP_L3_23(m, d) m(~, 23, d)
#define BPP_L3_25(m, d) BPP_L3_24(m, d) m(~, 24, d)
#define BPP_L3_26(m, d) BPP_L3_25(m, d) m(~, 25, d)
#define BPP_L3_27(m, d) BPP_L3_26(m, d) m(~, 26, d)
#define BPP_L3_28(m, d) BPP_L3_27(m, d) m(~, 27, d)
#define BPP_L3_29(m, d) BPP_L3_28(m, d) m(~, 28, d)
#define BPP_L3_30(m, d) BPP_L3_29(m, d) m(~, 29, d)
#define BPP_L3_31(m, d) BPP_L3_30(m, d) m(~, 30, d)
#define BPP_L3_32(m, d) BPP_L3_31(m, d) m(~, 31, d)
