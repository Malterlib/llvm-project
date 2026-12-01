// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Assignment 17f, item 5 (the fourth engine audit's var/a2h2.cpp), withdrawn in Assignment 18 item 5: the object a
// member function is called on is not a hand-out (CONTRACTS.md §2.5.0 after the fifth audit); the member function's
// body reading a member before it has its value is reported by neither engine (a shared gap). One reported line keeps
// the test's expectations non-empty.
#include "malterlib-actor-phase.h"
inline constexpr int gc_X = 1;
void fg_Need(DMibStaticStorage int const *_p);
struct CSub { DMibStaticStorage int const *m_p = &gc_X; int f_Read() const { fg_Need(m_p); return 0; } };
struct CP { DMibStaticStorage int const *m_p = nullptr; };
int fg_ReadP(CP const &_P) { fg_Need(_P.m_p); return 0; }
struct H1 { int m_i; CSub m_Sub; H1() : m_i(m_Sub.f_Read()) {} }; // B m_Sub not constructed
struct H1b { int m_i = m_Sub.f_Read(); CSub m_Sub; }; // B
struct H1c { int m_i; CSub m_Sub; H1c() : m_i((&m_Sub)->f_Read()) {} }; // B
struct H1d { int m_i; CSub m_Sub; H1d() : m_i([this] { return m_Sub.f_Read(); }()) {} }; // B in place lambda
struct H1e { int m_i; DMibStaticStorage int const *m_p = &gc_X; int f_Self() { fg_Need(m_p); return 0; } H1e() : m_i(f_Self()) {} }; // B own member function
struct H6c { int m_i = fg_ReadP(this->m_P); CP m_P{&gc_X}; };
void use() { H6c h; H1b b; (void)h; (void)b; }
void fg_Control() { int L = 0; fg_Need(&L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
