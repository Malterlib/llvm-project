// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// What a declaration that names another twice can call is told once for each (CalledPointers.cpp): forty levels of each kind, each of which
// would double the work of the one before. W: reported.
#include "malterlib-actor-phase.h"
struct CD { int m_V = 0; }; using PK = void (*)(DMibKeepsArgument CD const &); bool fg_B();
// decltype
void f1(void (*p)(DMibKeepsArgument CD const &))
{
	decltype(p) q0 = p;
	decltype(fg_B() ? q0 : q0) q1 = q0;
	decltype(fg_B() ? q1 : q1) q2 = q1;
	decltype(fg_B() ? q2 : q2) q3 = q2;
	decltype(fg_B() ? q3 : q3) q4 = q3;
	decltype(fg_B() ? q4 : q4) q5 = q4;
	decltype(fg_B() ? q5 : q5) q6 = q5;
	decltype(fg_B() ? q6 : q6) q7 = q6;
	decltype(fg_B() ? q7 : q7) q8 = q7;
	decltype(fg_B() ? q8 : q8) q9 = q8;
	decltype(fg_B() ? q9 : q9) q10 = q9;
	decltype(fg_B() ? q10 : q10) q11 = q10;
	decltype(fg_B() ? q11 : q11) q12 = q11;
	decltype(fg_B() ? q12 : q12) q13 = q12;
	decltype(fg_B() ? q13 : q13) q14 = q13;
	decltype(fg_B() ? q14 : q14) q15 = q14;
	decltype(fg_B() ? q15 : q15) q16 = q15;
	decltype(fg_B() ? q16 : q16) q17 = q16;
	decltype(fg_B() ? q17 : q17) q18 = q17;
	decltype(fg_B() ? q18 : q18) q19 = q18;
	decltype(fg_B() ? q19 : q19) q20 = q19;
	decltype(fg_B() ? q20 : q20) q21 = q20;
	decltype(fg_B() ? q21 : q21) q22 = q21;
	decltype(fg_B() ? q22 : q22) q23 = q22;
	decltype(fg_B() ? q23 : q23) q24 = q23;
	decltype(fg_B() ? q24 : q24) q25 = q24;
	decltype(fg_B() ? q25 : q25) q26 = q25;
	decltype(fg_B() ? q26 : q26) q27 = q26;
	decltype(fg_B() ? q27 : q27) q28 = q27;
	decltype(fg_B() ? q28 : q28) q29 = q28;
	decltype(fg_B() ? q29 : q29) q30 = q29;
	decltype(fg_B() ? q30 : q30) q31 = q30;
	decltype(fg_B() ? q31 : q31) q32 = q31;
	decltype(fg_B() ? q32 : q32) q33 = q32;
	decltype(fg_B() ? q33 : q33) q34 = q33;
	decltype(fg_B() ? q34 : q34) q35 = q34;
	decltype(fg_B() ? q35 : q35) q36 = q35;
	decltype(fg_B() ? q36 : q36) q37 = q36;
	decltype(fg_B() ? q37 : q37) q38 = q37;
	decltype(fg_B() ? q38 : q38) q39 = q38;
	CD L; q39(L); // W
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
}
// auto
void f2(void (*p)(DMibKeepsArgument CD const &))
{
	auto q0 = p;
	auto q1 = fg_B() ? q0 : q0;
	auto q2 = fg_B() ? q1 : q1;
	auto q3 = fg_B() ? q2 : q2;
	auto q4 = fg_B() ? q3 : q3;
	auto q5 = fg_B() ? q4 : q4;
	auto q6 = fg_B() ? q5 : q5;
	auto q7 = fg_B() ? q6 : q6;
	auto q8 = fg_B() ? q7 : q7;
	auto q9 = fg_B() ? q8 : q8;
	auto q10 = fg_B() ? q9 : q9;
	auto q11 = fg_B() ? q10 : q10;
	auto q12 = fg_B() ? q11 : q11;
	auto q13 = fg_B() ? q12 : q12;
	auto q14 = fg_B() ? q13 : q13;
	auto q15 = fg_B() ? q14 : q14;
	auto q16 = fg_B() ? q15 : q15;
	auto q17 = fg_B() ? q16 : q16;
	auto q18 = fg_B() ? q17 : q17;
	auto q19 = fg_B() ? q18 : q18;
	auto q20 = fg_B() ? q19 : q19;
	auto q21 = fg_B() ? q20 : q20;
	auto q22 = fg_B() ? q21 : q21;
	auto q23 = fg_B() ? q22 : q22;
	auto q24 = fg_B() ? q23 : q23;
	auto q25 = fg_B() ? q24 : q24;
	auto q26 = fg_B() ? q25 : q25;
	auto q27 = fg_B() ? q26 : q26;
	auto q28 = fg_B() ? q27 : q27;
	auto q29 = fg_B() ? q28 : q28;
	auto q30 = fg_B() ? q29 : q29;
	auto q31 = fg_B() ? q30 : q30;
	auto q32 = fg_B() ? q31 : q31;
	auto q33 = fg_B() ? q32 : q32;
	auto q34 = fg_B() ? q33 : q33;
	auto q35 = fg_B() ? q34 : q34;
	auto q36 = fg_B() ? q35 : q35;
	auto q37 = fg_B() ? q36 : q36;
	auto q38 = fg_B() ? q37 : q37;
	auto q39 = fg_B() ? q38 : q38;
	CD L; q39(L); // W
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
}
// alias templates
template <typename T> using Y0 = T;
template <typename T> using Y1 = Y0<T>;
template <typename T> using Y2 = Y1<T>;
template <typename T> using Y3 = Y2<T>;
template <typename T> using Y4 = Y3<T>;
template <typename T> using Y5 = Y4<T>;
template <typename T> using Y6 = Y5<T>;
template <typename T> using Y7 = Y6<T>;
template <typename T> using Y8 = Y7<T>;
template <typename T> using Y9 = Y8<T>;
template <typename T> using Y10 = Y9<T>;
template <typename T> using Y11 = Y10<T>;
template <typename T> using Y12 = Y11<T>;
template <typename T> using Y13 = Y12<T>;
template <typename T> using Y14 = Y13<T>;
template <typename T> using Y15 = Y14<T>;
template <typename T> using Y16 = Y15<T>;
template <typename T> using Y17 = Y16<T>;
template <typename T> using Y18 = Y17<T>;
template <typename T> using Y19 = Y18<T>;
template <typename T> using Y20 = Y19<T>;
template <typename T> using Y21 = Y20<T>;
template <typename T> using Y22 = Y21<T>;
template <typename T> using Y23 = Y22<T>;
template <typename T> using Y24 = Y23<T>;
template <typename T> using Y25 = Y24<T>;
template <typename T> using Y26 = Y25<T>;
template <typename T> using Y27 = Y26<T>;
template <typename T> using Y28 = Y27<T>;
template <typename T> using Y29 = Y28<T>;
template <typename T> using Y30 = Y29<T>;
template <typename T> using Y31 = Y30<T>;
template <typename T> using Y32 = Y31<T>;
template <typename T> using Y33 = Y32<T>;
template <typename T> using Y34 = Y33<T>;
template <typename T> using Y35 = Y34<T>;
template <typename T> using Y36 = Y35<T>;
template <typename T> using Y37 = Y36<T>;
template <typename T> using Y38 = Y37<T>;
template <typename T> using Y39 = Y38<T>;
void f3(Y39<PK> p) { CD L; p(L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
// default arguments of functions that give back what they are given
#define PART DMibReturnsPart()
PK fg_0(PART PK a, PART PK b);
inline PK g_p;
PK fg_1(PART PK a = g_p, PART PK b = g_p);
PK fg_2(PART PK a = fg_1(), PART PK b = fg_1());
PK fg_3(PART PK a = fg_2(), PART PK b = fg_2());
PK fg_4(PART PK a = fg_3(), PART PK b = fg_3());
PK fg_5(PART PK a = fg_4(), PART PK b = fg_4());
PK fg_6(PART PK a = fg_5(), PART PK b = fg_5());
PK fg_7(PART PK a = fg_6(), PART PK b = fg_6());
PK fg_8(PART PK a = fg_7(), PART PK b = fg_7());
PK fg_9(PART PK a = fg_8(), PART PK b = fg_8());
PK fg_10(PART PK a = fg_9(), PART PK b = fg_9());
PK fg_11(PART PK a = fg_10(), PART PK b = fg_10());
PK fg_12(PART PK a = fg_11(), PART PK b = fg_11());
PK fg_13(PART PK a = fg_12(), PART PK b = fg_12());
PK fg_14(PART PK a = fg_13(), PART PK b = fg_13());
PK fg_15(PART PK a = fg_14(), PART PK b = fg_14());
PK fg_16(PART PK a = fg_15(), PART PK b = fg_15());
PK fg_17(PART PK a = fg_16(), PART PK b = fg_16());
PK fg_18(PART PK a = fg_17(), PART PK b = fg_17());
PK fg_19(PART PK a = fg_18(), PART PK b = fg_18());
PK fg_20(PART PK a = fg_19(), PART PK b = fg_19());
PK fg_21(PART PK a = fg_20(), PART PK b = fg_20());
PK fg_22(PART PK a = fg_21(), PART PK b = fg_21());
PK fg_23(PART PK a = fg_22(), PART PK b = fg_22());
PK fg_24(PART PK a = fg_23(), PART PK b = fg_23());
PK fg_25(PART PK a = fg_24(), PART PK b = fg_24());
PK fg_26(PART PK a = fg_25(), PART PK b = fg_25());
PK fg_27(PART PK a = fg_26(), PART PK b = fg_26());
PK fg_28(PART PK a = fg_27(), PART PK b = fg_27());
PK fg_29(PART PK a = fg_28(), PART PK b = fg_28());
PK fg_30(PART PK a = fg_29(), PART PK b = fg_29());
PK fg_31(PART PK a = fg_30(), PART PK b = fg_30());
PK fg_32(PART PK a = fg_31(), PART PK b = fg_31());
PK fg_33(PART PK a = fg_32(), PART PK b = fg_32());
PK fg_34(PART PK a = fg_33(), PART PK b = fg_33());
PK fg_35(PART PK a = fg_34(), PART PK b = fg_34());
PK fg_36(PART PK a = fg_35(), PART PK b = fg_35());
PK fg_37(PART PK a = fg_36(), PART PK b = fg_36());
PK fg_38(PART PK a = fg_37(), PART PK b = fg_37());
PK fg_39(PART PK a = fg_38(), PART PK b = fg_38());
void f4() { CD L; fg_39()(L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
