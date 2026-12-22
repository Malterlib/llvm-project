// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// A class that keeps what a parameter declared DMibKeepsArgument is given, by a reference or a pointer, is trusted by its makers to
// keep it no longer than the object (R121): its own bodies are asked (R123). W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
#include "malterlib-not-given-back.h"
#include "malterlib-concurrency.h"
struct CD { int m_V = 0; ~CD(); }; struct CFo { CFo(); template <typename F> CFo(DMibKeepsArgument F &&_f) : m_p(new auto(_f)) {} CFo(CFo const &); CFo(CFo &&); CFo &operator = (CFo const &); ~CFo(); void operator () () const; void *m_p; };
struct CV { CFo m_f; int m_n = 0; CV(); CV(CV const &); CV &operator = (CV const &); ~CV(); void f_Insert(DMibKeepsArgument CFo &&_f); void f_Run(); void f_RunN(int _n) const; CFo &f_Get(); CFo const &f_GetC() const; void f_Link(CV &_o); };
inline CV g_V; inline CV *g_pV; inline CFo g_f; inline int g_n; void fg_Un(CV &_v); void fg_UnC(CV const &_v); void fg_Keep(DMibKeepsArgument CV const &_v); void fg_Look(DMibNotGivenBack CV const &_v); void fg_RunIP(DMibRunsGivenFunctionInPlace CFo const &_f);
#define KR(N) (DMibKeepsArgument CV &_r) : m_r(_r) {} CV &m_r; N
// Each keeper: what its bodies do with what it keeps.
struct K01 { K01 KR(~K01() { g_V = m_r; }) }; // W the destructor copies it out
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'm_r' refers to what '_r' is given, which is declared to be kept only by this object (DMibKeepsArgument), but here it, a {{.*}}
struct K02 { K02(DMibKeepsArgument CV const &_r) : m_r(_r) {} CV const &m_r; ~K02() { g_V = m_r; } }; // W to const
// CHECK-MESSAGES: :[[@LINE-1]]:93: warning: 'm_r' refers to what '_r' is given, which is declared to be kept only by this object (DMibKeepsArgument), but here it, a {{.*}}
struct K03 { K03(DMibKeepsArgument CV *_p) : m_p(_p) {} CV *m_p; ~K03() { g_V = *m_p; } }; // W a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: 'm_p' refers to what '_p' is given, which is declared to be kept only by this object (DMibKeepsArgument), but here it, a {{.*}}
struct K04 { K04 KR(~K04() { m_r.f_Run(); m_r.m_n = 2; m_r.f_RunN(3); g_n = m_r.m_n; }) }; // C only used
struct K05 { K05 KR(void f_Go() { g_pV = &m_r; }) }; // W its address stored
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'm_r' refers to what '_r' is given, which is declared to be kept only by this object (DMibKeepsArgument), but here it, a {{.*}}
struct K06 { K06 KR(void f_Go() { g_f = m_r.m_f; }) }; // W a part copied out
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'm_r' refers to what '_r' is given, which is declared to be kept only by this object (DMibKeepsArgument), but here it, a {{.*}}
struct K07 { K07 KR(void f_Go() { g_f = m_r.f_Get(); }) }; // W what it gives copied out
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'm_r' refers to what '_r' is given, which is declared to be kept only by this object (DMibKeepsArgument), but here it, a {{.*}}
struct K08 { K08 KR(void f_Go() { fg_Un(m_r); }) }; // W given undeclared
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'm_r' refers to what '_r' is given, which is declared to be kept only by this object (DMibKeepsArgument), but here it, a {{.*}}
struct K09 { K09 KR(void f_Go() { fg_UnC(m_r); }) }; // W given undeclared, to const
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'm_r' refers to what '_r' is given, which is declared to be kept only by this object (DMibKeepsArgument), but here it, a {{.*}}
struct K10 { K10 KR(void f_Go() { fg_Keep(m_r); }) }; // W given to a keeper
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'm_r' refers to what '_r' is given, which is declared to be kept only by this object (DMibKeepsArgument), but here it, a {{.*}}
struct K11 { K11 KR(void f_Go() { fg_Look(m_r); fg_RunIP(m_r.m_f); }) }; // C declared harmless
struct K12 { K12 KR(CV &f_Get() { return m_r; }) }; // W returned, undeclared
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'm_r' refers to what '_r' is given, which is declared to be kept only by this object (DMibKeepsArgument), but here it, a {{.*}}
struct K13 { K13 KR(DMibReturnsReachable() CV &f_Get() { return m_r; }) }; // C returned as declared
struct K14 { K14 KR(CV f_Get() { return m_r; }) }; // W returned by value
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'm_r' refers to what '_r' is given, which is declared to be kept only by this object (DMibKeepsArgument), but here it, a {{.*}}
struct K15 { K15 KR(void f_Go() { throw m_r; }) }; // W thrown
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'm_r' refers to what '_r' is given, which is declared to be kept only by this object (DMibKeepsArgument), but here it, a {{.*}}
struct K16 { K16 KR(void f_Go() { [this] { g_V = m_r; }(); }) }; // W in a closure
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'm_r' refers to what '_r' is given, which is declared to be kept only by this object (DMibKeepsArgument), but here it, a {{.*}}
struct K17 { K17 KR(void f_Go() { CV &r = m_r; g_V = r; }) }; // W by another name
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'm_r' refers to what '_r' is given, which is declared to be kept only by this object (DMibKeepsArgument), but here it, a {{.*}}
struct K18 { K18 KR(void f_Go() { CV v = m_r; v.f_Run(); }) }; // C a local copy that is run
struct K19 { K19 KR(void f_Go() { CFo f = m_r.f_GetC(); f(); }) }; // C a local copy that is run
struct K20 { void f_Keep(DMibKeepsArgument CV &_r) { m_p = &_r; } CV *m_p = nullptr; void f_Drop() { m_p = nullptr; } ~K20() { if (m_p) g_V = *m_p; } }; // W bound by a member function
// CHECK-MESSAGES: :[[@LINE-1]]:144: warning: 'm_p' refers to what '_r' is given, which is declared to be kept only by this object (DMibKeepsArgument), but here it, a {{.*}}
struct K21 { K21(CV &_r) : m_r(_r) {} CV &m_r; ~K21() { g_V = m_r; } }; // C undeclared: reported where it is given
struct K22 { K22 KR(~K22();) }; // C no body
struct K23b { K23b(DMibKeepsArgument CV &_r) : m_r(_r) {} CV &m_r; }; struct K23 : K23b { using K23b::K23b; void f_Go() { g_V = m_r; } }; // W a base's member
// CHECK-MESSAGES: :[[@LINE-1]]:129: warning: 'm_r' refers to what '_r' is given, which is declared to be kept only by this object (DMibKeepsArgument), but here it, a {{.*}}
template <typename T> struct TK { TK(DMibKeepsArgument T &_r) : m_r(_r) {} T &m_r; ~TK() { g_V = m_r; } }; void fg_TK() { CV v; TK<CV> k(v); } // W a template
// CHECK-MESSAGES: :[[@LINE-1]]:98: warning: 'm_r' refers to what '_r' is given, which is declared to be kept only by this object (DMibKeepsArgument), but here it, a {{.*}}
struct K25 { K25 KR(void f_Go(K25 &_o) { g_V = _o.m_r; }) }; // W another object's
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'm_r' refers to what '_r' is given, which is declared to be kept only by this object (DMibKeepsArgument), but here it, a {{.*}}
struct K26 { K26 KR(void f_Go() { m_r = CV(); m_r.f_Insert([] {}); }) }; // C put into it
struct K27 { K27 KR(void f_Go() { m_r.f_Link(g_V); }) }; // W linked to a global
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'm_r' refers to what '_r' is given, which is declared to be kept only by this object (DMibKeepsArgument), but here it, a {{.*}}
struct K28 { K28 KR(void f_Go(CV &_o) { _o = m_r; }) }; // W into a parameter
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'm_r' refers to what '_r' is given, which is declared to be kept only by this object (DMibKeepsArgument), but here it, a {{.*}}
