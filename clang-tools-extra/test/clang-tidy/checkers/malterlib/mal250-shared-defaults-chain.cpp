// UNSUPPORTED: system-windows
// RUN: %python %S/Inputs/run-with-time-limit.py 20 clang-tidy %s '-checks=-*,malterlib-actor-phase' "-config={CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -std=c++23 -I %S/Inputs -Wno-everything | count 0
// RUN: %python %S/Inputs/run-with-time-limit.py 20 clang-tidy %s '-checks=-*,malterlib-actor-phase' "-config={CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -std=c++23 -I %S/Inputs -Wno-everything | count 0

// Every use of a default argument leads to the one expression of its parameter, and of a default member initializer to its
// member's: a chain where each uses the one before twice is walked once for each, not 2^30 times.
int g0(int = 0);
int g1(int = g0() + g0());
int g2(int = g1() + g1());
int g3(int = g2() + g2());
int g4(int = g3() + g3());
int g5(int = g4() + g4());
int g6(int = g5() + g5());
int g7(int = g6() + g6());
int g8(int = g7() + g7());
int g9(int = g8() + g8());
int g10(int = g9() + g9());
int g11(int = g10() + g10());
int g12(int = g11() + g11());
int g13(int = g12() + g12());
int g14(int = g13() + g13());
int g15(int = g14() + g14());
int g16(int = g15() + g15());
int g17(int = g16() + g16());
int g18(int = g17() + g17());
int g19(int = g18() + g18());
int g20(int = g19() + g19());
int g21(int = g20() + g20());
int g22(int = g21() + g21());
int g23(int = g22() + g22());
int g24(int = g23() + g23());
int g25(int = g24() + g24());
int g26(int = g25() + g25());
int g27(int = g26() + g26());
int g28(int = g27() + g27());
int g29(int = g28() + g28());
int g30(int = g29() + g29());
struct S0 { int a = 0; };
struct S1 { int a = S0{}.a + S0{}.a; };
struct S2 { int a = S1{}.a + S1{}.a; };
struct S3 { int a = S2{}.a + S2{}.a; };
struct S4 { int a = S3{}.a + S3{}.a; };
struct S5 { int a = S4{}.a + S4{}.a; };
struct S6 { int a = S5{}.a + S5{}.a; };
struct S7 { int a = S6{}.a + S6{}.a; };
struct S8 { int a = S7{}.a + S7{}.a; };
struct S9 { int a = S8{}.a + S8{}.a; };
struct S10 { int a = S9{}.a + S9{}.a; };
struct S11 { int a = S10{}.a + S10{}.a; };
struct S12 { int a = S11{}.a + S11{}.a; };
struct S13 { int a = S12{}.a + S12{}.a; };
struct S14 { int a = S13{}.a + S13{}.a; };
struct S15 { int a = S14{}.a + S14{}.a; };
struct S16 { int a = S15{}.a + S15{}.a; };
struct S17 { int a = S16{}.a + S16{}.a; };
struct S18 { int a = S17{}.a + S17{}.a; };
struct S19 { int a = S18{}.a + S18{}.a; };
struct S20 { int a = S19{}.a + S19{}.a; };
struct S21 { int a = S20{}.a + S20{}.a; };
struct S22 { int a = S21{}.a + S21{}.a; };
struct S23 { int a = S22{}.a + S22{}.a; };
struct S24 { int a = S23{}.a + S23{}.a; };
struct S25 { int a = S24{}.a + S24{}.a; };
struct S26 { int a = S25{}.a + S25{}.a; };
struct S27 { int a = S26{}.a + S26{}.a; };
struct S28 { int a = S27{}.a + S27{}.a; };
struct S29 { int a = S28{}.a + S28{}.a; };
struct S30 { int a = S29{}.a + S29{}.a; };
void f() { [] {}(); g30(); }
void f_Init() { [] {}(); (void)S30{}.a; }
void f_In() { int n = 0; auto l = [&] { n = g30() + S30{}.a; }; l(); }
void f_Given(int _n) { auto l = [](int _i = g30()) { return _i; }; l(); (void)l(_n); }
