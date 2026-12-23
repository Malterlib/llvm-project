// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs
// A closure put into a part of a local: in place only where no destructor on the way can give it out. Known false: a function type that the configuration does not list. y08 to y10, given to a function of the holder: for the rule of what holders do at their end.
#include "mal250-closure-own-root.h"
#define K DMibKeepsArgument
struct CLock { CLock(); CLock(CLock const &); ~CLock(); void f_Use() const; int m_n; };
struct CFn { CFn(); template <typename F> CFn(K F const &_f) : m_p(new F(_f)) {} CFn(CFn const &); CFn &operator = (CFn const &); ~CFn(); void operator () () const; void *m_p; }; inline CFn g_Out;
struct SO { CFn m_f; SO(); template <typename F> SO(K F const &_f) : m_f(_f) {} ~SO() { g_Out = m_f; } };
// CHECK-MESSAGES: :[[@LINE-1]]:97: warning: 'm_f' can refer to what 'SO' is given to keep only as long as the object lives (DMibKeepsArgument), but here i{{.*}}
struct SOu { CFn m_f; SOu(); template <typename F> SOu(K F const &_f) : m_f(_f) {} ~SOu(); };
struct SP { CFn m_f; int m_n = 0; };
template <typename T> struct TV { TV(); TV(TV const &); ~TV(); void f_Insert(K T const &_v); T &operator [] (int); };
struct SKs { CFn m_f; void f_Set(K CFn const &_f); void f_Go() const; ~SKs() { g_Out = m_f; } };
// CHECK-MESSAGES: :[[@LINE-1]]:88: warning: 'm_f' can refer to what 'SKs' is given to keep only as long as the object lives (DMibKeepsArgument), but here {{.*}}
struct SKo { CFn m_f; void f_Set(K CFn const &_f); void f_Go() const; ~SKo(); };
struct SKn { CFn m_f; void f_Set(K CFn const &_f); void f_Go() const; };
struct SIn { SO m_o; DMibReturnsPart() CFn &f_F(); };
struct SBs : SO { DMibReturnsPart() CFn &f_F(); };
struct SGr { SP m_P; DMibReturnsPart() SP &f_GP(); ~SGr() { g_Out = m_P.m_f; } };
using NMib::NContainer::TCVector;
void y01() { CLock L; SO B[2]; B[0] = SO([&] { L.f_Use(); }); } // W element with a destructor
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void y02() { CLock L; SO B[2]; B[0] = [&] { L.f_Use(); }; } // W converted
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void y03() { CLock L; TCVector<SO> B; B[0] = SO([&] { L.f_Use(); }); } // W in a collection
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:50: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void y04() { CLock L; TCVector<SO> B; B[0].m_f = CFn([&] { L.f_Use(); }); } // W in a collection, member
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void y05() { CLock L; TCVector<SP> B; B[0].m_f = CFn([&] { L.f_Use(); }); B[0].m_f(); } // known false: C plain element
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void y06() { CLock L; TCVector<CFn> B; B[0] = CFn([&] { L.f_Use(); }); B[0](); } // known false: C
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void y07() { CLock L; TV<CFn> B; B[0] = CFn([&] { L.f_Use(); }); B[0](); } // ? a collection not known
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void y08() { CLock L; TV<CFn> B; B.f_Insert([&] { L.f_Use(); }); B[0](); } // ? the same (reported as on the pushed head)
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void y09() { CLock L; SKs B; B.f_Set([&] { L.f_Use(); }); } // not told here: its destructor gives it out (reported as on the pushed head)
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void y10() { CLock L; SKo B; B.f_Set([&] { L.f_Use(); }); } // W? untold
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void y11() { CLock L; SKn B; B.f_Set([&] { L.f_Use(); }); } // C none (reported as on the pushed head)
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void y12() { CLock L; SIn B; B.f_F() = CFn([&] { L.f_Use(); }); } // W a part's
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void y13() { CLock L; SBs B; B.f_F() = CFn([&] { L.f_Use(); }); } // W a base's
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void y14() { CLock L; SO B[2] = {SO([&] { L.f_Use(); }), SO()}; } // W a list
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void y15() { CLock L; SP B[1] = {{CFn([&] { L.f_Use(); }), 1}}; } // known false: C a list of plain
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void y16() { CLock L; TCVector<SO> B; B.f_Insert(SO([&] { L.f_Use(); })); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void y17() { CLock L; SOu B[2]; B[0] = SOu([&] { L.f_Use(); }); } // W? untold
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void y18() { CLock L; TCVector<TCVector<SO>> B; B[0][0].m_f = CFn([&] { L.f_Use(); }); } // W deep
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void y19() { CLock L; SP B[2]; B[0].m_f = CFn([&] { L.f_Use(); }); B[0].m_f(); } // known false: C array of plain
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void y20() { CLock L; NMib::NFunction::TCFunction<void ()> B[2]; B[0] = [&] { L.f_Use(); }; B[0](); } // C array of functions
void y21() { CLock L; SGr B; B.f_GP().m_f = CFn([&] { L.f_Use(); }); } // W through a getter
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void y22() { CLock L; SGr B[2]; B[0].m_P.m_f = [&] { L.f_Use(); }; } // W a member of an element
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void y23() { CLock L; SGr B; CFn f = CFn([&] { L.f_Use(); }); B.f_GP().m_f = f; } // W a function object first
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
