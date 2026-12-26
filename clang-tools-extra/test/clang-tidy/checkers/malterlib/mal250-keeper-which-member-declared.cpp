// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=S %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -DSEEN -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=D %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// The same with what is declared of the other member, and what its function does with it (R373 (a)). W: a defect, C: right.
#include "malterlib-actor-phase.h"
#include "malterlib-not-given-back.h"
#ifdef SEEN
#define I(...) : __VA_ARGS__ {}
#define B(...) __VA_ARGS__
#else
#define I(...) ;
#define B(...) ;
#endif
#define KA DMibKeepsArgument
using namespace NMib::NConcurrency; using namespace NMib::NContainer;
struct CFo { CFo(); template <typename F> CFo(KA F const &_f); CFo(CFo const &); CFo &operator = (CFo const &); ~CFo(); void operator () () const; void *m_p; };
struct CV { CFo m_f; int m_n = 0; }; inline CV g_V; inline CV *g_pV; inline CV const *g_pcV; void fg_Reg(DMibStaticStorage CV *_p);
struct M01 { CV *m_p; CV m_O; M01(KA CV &_r) I(m_p(&_r))
	DMibUnverified void o() { g_V = m_O; } }; // C answered by DMibUnverified?
struct M02 { CV *m_p; DMibOwnedPart CV *m_O; M02(KA CV &_r) I(m_p(&_r))
	void o() { g_V = *m_O; } }; // C an owned part?
// CHECK-MESSAGES-D: :[[@LINE-1]]:19: warning: 'm_O' can refer to what 'M02' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it ho{{.*}}
// CHECK-MESSAGES-S: :[[@LINE-2]]:19: warning: 'm_O' can refer to what 'M02' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it ho{{.*}}
struct M03 { CV *m_p; DMibStaticStorage CV *m_O; M03(KA CV &_r) I(m_p(&_r))
// CHECK-MESSAGES-S: :[[@LINE-1]]:45: warning: 'm_O' is declared to point to what has static storage duration (DMibStaticStorage), but has no default member initializer, so it can hold an {{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:45: warning: 'm_O' is declared to point to what has static storage duration (DMibStaticStorage), but has no default member initializer, so it can hold an {{.*}}
	void o() { g_pV = m_O; } }; // C static storage declared
struct M04 { CV *m_p; CV m_O; M04(KA CV &_r) I(m_p(&_r))
	CV f_Give() { return m_O; } }; // C given back
struct M05 { CV *m_p; CV m_O; M05(KA CV &_r) I(m_p(&_r))
	void o(CV &_o) { _o = m_O; } }; // C into the caller's object
struct M06 { CV const *m_p; CV m_O; M06(KA CV const &_r) I(m_p(&_r)) void s(CV const &_r) B({ m_O = _r; })
	void o() { g_V = m_O; } }; // C the member set by an undeclared setter
// CHECK-MESSAGES-D: :[[@LINE-1]]:19: warning: 'm_O' can refer to what 'M06' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it ho{{.*}}
// CHECK-MESSAGES-S: :[[@LINE-2]]:19: warning: 'm_O' can refer to what 'M06' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it ho{{.*}}
