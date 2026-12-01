// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Assignment 17f, item 5 (the fourth engine audit's var/a2h2.cpp): the object a member function is called on is handed
// out like any other argument: a member function called on an object or sub-object that doesn't have its value yet is
// a read of its annotated members (both engines missed it).
#include "malterlib-actor-phase.h"
inline constexpr int gc_X = 1;
void fg_Need(DMibStaticStorage int const *_p);
struct CSub { DMibStaticStorage int const *m_p = &gc_X; int f_Read() const { fg_Need(m_p); return 0; } };
struct CP { DMibStaticStorage int const *m_p = nullptr; };
int fg_ReadP(CP const &_P) { fg_Need(_P.m_p); return 0; }
struct H1 { int m_i; CSub m_Sub; H1() : m_i(m_Sub.f_Read()) {} }; // B m_Sub not constructed
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is read here before it is given its value{{.*}}
struct H1b { int m_i = m_Sub.f_Read(); CSub m_Sub; }; // B
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is read here before it is given its value{{.*}}
struct H1c { int m_i; CSub m_Sub; H1c() : m_i((&m_Sub)->f_Read()) {} }; // B
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is read here before it is given its value{{.*}}
struct H1d { int m_i; CSub m_Sub; H1d() : m_i([this] { return m_Sub.f_Read(); }()) {} }; // B in place lambda
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is read here before it is given its value{{.*}}
struct H1e { int m_i; DMibStaticStorage int const *m_p = &gc_X; int f_Self() { fg_Need(m_p); return 0; } H1e() : m_i(f_Self()) {} }; // B own member function
// CHECK-MESSAGES: :[[@LINE-1]]:118: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is read here before it is given its value{{.*}}
struct H6c { int m_i = fg_ReadP(this->m_P); CP m_P{&gc_X}; };
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is read here before it is given its value{{.*}}
void use() { H6c h; H1b b; (void)h; (void)b; }
