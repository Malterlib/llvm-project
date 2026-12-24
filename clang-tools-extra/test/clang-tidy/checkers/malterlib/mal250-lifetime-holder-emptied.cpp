// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// A local declared before what it views, whose end reads it (7.5.2, 7.5.4a): right where the view is taken out again on every way to
// the end of what it views, also of an exception.
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
#define K DMibKeepsArgument
#define KC [[clang::annotate("malterlib-keeps-copy-of-argument")]]
struct CD { int m_V = 0; CD(); ~CD(); void f_Get() const; }; void fg_Use(CD const *_p); extern bool g_b; extern int g_n; void fg_May(); void fg_No() noexcept; inline CD g_D;
struct CEnd { CD const *m_p = nullptr; ~CEnd() { fg_Use(m_p); } void f_Set(K CD const *_p); void f_SetN(K CD const *_p) noexcept; DMibReplacesHeldValue void f_Clear() noexcept; void f_Undeclared(); };
struct CPl { CD const *m_p = nullptr; }; struct CHp { CPl m_P; int m_n; ~CHp(); };
struct CFn { CFn(); template <typename F> CFn(K F const &_f) : m_p(new F(_f)) {} CFn(K KC CFn const &); CFn &operator = (K KC CFn const &); ~CFn(); void operator () () const; DMibReplacesHeldValue void f_Clear() noexcept; void *m_p; };
template <typename T> struct TLi { TLi(); ~TLi(); void f_Insert(KC T const &_v); DMibReturnsPart() T &operator [] (int _i); DMibReplacesHeldValue void f_Clear() noexcept; DMibOwnedPart T *m_p; };
using NMib::NContainer::TCVector; using NMib::NContainer::TCMap;
// taken out again before the local ends
void a01() { CEnd E; CD D; E.m_p = &D; E.m_p = nullptr; } // C nothing between
void a02() { CEnd E; CD D; E.m_p = &D; fg_No(); E.m_p = &g_D; } // C nothing between that throws
void a03() { CEnd E; CD D; E.f_SetN(&D); E.f_Clear(); } // C by a declared clear
void a07() { CEnd E; CD D; E.f_Set(&D); E.f_Clear(); } // W what puts it there can throw after that
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'D' ends with its scope, but what refers to it is kept here {{.*}}
void a04() { CHp H; CD D; H.m_P.m_p = &D; H.m_P = CPl(); } // C what is around it is replaced
void a05() { CEnd E; { CD D; E.m_p = &D; E.m_p = nullptr; } } // W known false: an inner scope, where only the holder's own whole value counts
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'D' ends with its scope, but what refers to it is kept here {{.*}}
void a06() { CEnd E; CD D; if (g_b) { E.m_p = &D; E.m_p = nullptr; } } // C on a way
// not on every way
void b01() { CEnd E; CD D; E.m_p = &D; if (g_b) E.m_p = nullptr; } // W on one way only
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'D' ends with its scope, but what refers to it is kept here {{.*}}
void b02() { CEnd E; CD D; E.m_p = &D; fg_May(); E.m_p = nullptr; } // W an exception between
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'D' ends with its scope, but what refers to it is kept here {{.*}}
void b03() { CEnd E; CD D; E.m_p = &D; if (g_b) return; E.m_p = nullptr; } // W returned before
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'D' ends with its scope, but what refers to it is kept here {{.*}}
void b04() { CEnd E; CD D; E.m_p = nullptr; E.m_p = &D; } // W before
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'D' ends with its scope, but what refers to it is kept here {{.*}}
void b05() { CEnd E; CD D; E.m_p = &D; E.f_Undeclared(); } // W a function that declares nothing
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'D' ends with its scope, but what refers to it is kept here {{.*}}
void b06() { CEnd E; CEnd F; CD D; E.m_p = &D; F.m_p = nullptr; } // W another
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'D' ends with its scope, but what refers to it is kept here {{.*}}
void b07() { CHp H; CD D; H.m_P.m_p = &D; H.m_n = 1; } // W another member
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'D' ends with its scope, but what refers to it is kept here {{.*}}
void b08() { CEnd E[2]; CD D; E[0].m_p = &D; E[1].m_p = nullptr; } // W another element
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'D' ends with its scope, but what refers to it is kept here {{.*}}
void b09(int i) { CEnd E[2]; CD D; E[i].m_p = &D; E[0].m_p = nullptr; } // W maybe another element
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'D' ends with its scope, but what refers to it is kept here {{.*}}
void b10() { TLi<CEnd> E; CD D; E[0].m_p = &D; E[1].m_p = nullptr; } // W another element of a list
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'D' ends with its scope, but what refers to it is kept here {{.*}}
void b11() { TLi<CEnd> E; CD D; E[0].m_p = &D; E.f_Clear(); } // C the whole list
void b12() { CEnd E; CD D; for (int i = 0; i < 2; ++i) { E.m_p = nullptr; E.m_p = &D; } } // W the last round
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: 'D' ends with its scope, but what refers to it is kept here {{.*}}
// right
void c01() { CD D; CEnd E; E.m_p = &D; } // C the order
void c02() { TCVector<CD *> V; CD D; V.f_Insert(&D); } // C raw pointers
void c03() { TLi<CD> V; CD D; V.f_Insert(D); } // C a copy
void c04() { CPl P; CD D; P.m_p = &D; } // C reads nothing
void c05() { CD const *p; CD D; p = &D; fg_Use(p); } // C a pointer
void c06() { CEnd E; static CD D; E.m_p = &D; } // C static
void c07(CD &_r) { CEnd E; E.m_p = &_r; } // C the caller's
void c08() { CEnd E; CD D; g_n = D.m_V; E.m_p = &g_D; } // C another
void c09() { CFn f; CD D; f = [d = D] { d.f_Get(); }; } // C a copy
void c10() { TLi<CEnd> A; TLi<CEnd> B; for (int i = 0; i < 2; ++i) A[i] = B[i]; } // C copied out of a later list
void c11() { CD const *&r = *new CD const *; CD D; r = nullptr; (void)D; } // C
// wrong
void w01() { CEnd E; CD D; E.f_Set(&D); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'D' ends with its scope, but what refers to it is kept here {{.*}}
void w02() { CFn f; CD D; f = [&] { D.f_Get(); }; f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'D' ends with its scope, but what refers to it is kept here {{.*}}
void w03() { TLi<CEnd> V; CD D; V[0].m_p = &D; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'D' ends with its scope, but what refers to it is kept here {{.*}}
void w04() { [&] { CEnd E; CD D; E.m_p = &D; }(); } // W on the spot
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'D' ends with its scope, but what refers to it is kept here {{.*}}
void w05() { auto l = [&] { CEnd E; CD D; E.m_p = &D; }; l(); } // W in a named closure
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'D' ends with its scope, but what refers to it is kept here {{.*}}
void w06() { CEnd E; CD D; auto l = [&] { E.m_p = &D; }; l(); } // W put there in a closure
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'D' ends with its scope, but what refers to it is kept here {{.*}}
void w07() { CEnd E; CD D[2]; for (auto &x : D) E.m_p = &x; } // ? an element's: with the names of parts (piece D)
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'D' ends with its scope, but what refers to it is kept here {{.*}}
void w08() { CEnd E; CD D; CD const *p = &D; E.m_p = p; } // W by a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'D' ends with its scope, but what refers to it is kept here {{.*}}
void w09() { for (int i = 0; i < 2; ++i) { CEnd E; CD D; E.m_p = &D; } } // W in a loop
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: 'D' ends with its scope, but what refers to it is kept here {{.*}}
void w10(bool b) { if (b) { CEnd E; CD D; E.m_p = &D; } } // W in a branch
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'D' ends with its scope, but what refers to it is kept here {{.*}}
struct CSetE { CD const *m_p = nullptr; ~CSetE(); void f_Set(DMibKeepsArgument CD const *_p) noexcept; }; bool fg_BE() noexcept; void fg_TE();
void z01() { CSetE E; CD D; CD const *p = nullptr; try { p = &D; fg_TE(); p = &g_D; } catch (int) { } E.m_p = p; } // W a store that an exception can have left
// CHECK-MESSAGES: :[[@LINE-1]]:111: warning: 'D' ends with its scope, but what refers to it is kept here {{.*}}
void z02() { CSetE E; CD D; try { fg_TE(); } catch (int) { if (fg_BE()) E.f_Set(&D); } while (fg_BE()) { } E.m_p = E.m_p; } // W read back after a handler
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: 'D' ends with its scope, but what refers to it is kept here {{.*}}
void z03() { CSetE E; CD D; if (fg_BE()) { E.m_p = &D; __builtin_trap(); } } // C the program ends there
