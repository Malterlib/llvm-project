// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase,malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// What a closure in place puts into a holder of its maker is judged by the maker's variable and ITS place in the order of
// declarations: a holder declared after the local that what it holds refers to ends first (7.5.2). W: reported, C: clean.
#include "malterlib-actor-phase.h"
struct CD { int m_V = 0; };
using FFn = NMib::NFunction::TCFunction<void ()>;
#define COPIES [[clang::annotate("malterlib-keeps-copy-of-argument")]] // (as the framework's containers: a copy is a local's own, 7.5.3 (6))
struct CVec { CVec(); CVec(COPIES CVec const &); CVec(COPIES CVec &&); CVec &operator = (COPIES CVec const &); CVec &operator = (COPIES CVec &&); ~CVec(); void f_Insert(DMibKeepsArgument FFn &&_f); FFn m_f; };
inline CVec g_Vec;
void fg_UseP(CD const *_p);
void f_b1() { CD L; CVec C; auto fIns = [&] { CVec C2; C2.f_Insert([&] { (void)L; }); C = C2; }; fIns(); } // C C ends first
void f_b2() { CVec C; CD L; auto fIns = [&] { CVec C2; C2.f_Insert([&] { (void)L; }); C = C2; }; fIns(); } // W C ends after L
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void f_b3() { CD L; CVec C; auto fIns = [&] { C.f_Insert([&] { (void)L; }); }; fIns(); } // C
void f_b9() { CD L; CVec C; auto fIns = [&](CVec &r) { CVec C2; C2.f_Insert([&] { (void)L; }); r = C2; }; fIns(C); } // C
void f_c1() { CVec C; CD L; auto fIns = [&](CVec &r) { CVec C2; C2.f_Insert([&] { (void)L; }); r = C2; }; fIns(C); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void f_c2() { CD L; auto fIns = [&] { CVec C2; C2.f_Insert([&] { (void)L; }); g_Vec = C2; }; fIns(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void f_c3() { CD L; CVec C; CVec C2; C2.f_Insert([&] { (void)L; }); C = C2; } // C direct
void f_c4() { CVec C; CD L; CVec C2; C2.f_Insert([&] { (void)L; }); C = C2; } // W direct
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void f_c5() { CD L; CVec C; auto fIns = [&] { CVec C2; C2.f_Insert([&] { (void)L; }); C = C2; }; fIns(); g_Vec = C; } // W it leaves later
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void f_c6() { CD L; CVec C; auto fIns = [&] { CD M; CVec C2; C2.f_Insert([&] { (void)L; (void)M; }); C = C2; }; fIns(); } // W M ends with the closure's body; L ends after C
// CHECK-MESSAGES: :[[@LINE-1]]:75: warning: 'M' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void f_c7(CVec &o_C) { CD L; CVec C2; C2.f_Insert([&] { (void)L; }); o_C = C2; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void f_c8() { CD const *p = nullptr; { CD L; CVec C; auto fIns = [&] { CVec C2; C2.f_Insert([=] { fg_UseP(p); }); C = C2; }; fIns(); } } // C
