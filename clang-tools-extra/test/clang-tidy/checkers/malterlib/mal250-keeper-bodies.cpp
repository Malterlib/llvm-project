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
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'm_r' can refer to what 'K01' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct K02 { K02(DMibKeepsArgument CV const &_r) : m_r(_r) {} CV const &m_r; ~K02() { g_V = m_r; } }; // W to const
// CHECK-MESSAGES: :[[@LINE-1]]:93: warning: 'm_r' can refer to what 'K02' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct K03 { K03(DMibKeepsArgument CV *_p) : m_p(_p) {} CV *m_p; ~K03() { g_V = *m_p; } }; // W a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: 'm_p' can refer to what 'K03' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct K04 { K04 KR(~K04() { m_r.f_Run(); m_r.m_n = 2; m_r.f_RunN(3); g_n = m_r.m_n; }) }; // C only used
struct K05 { K05 KR(void f_Go() { g_pV = &m_r; }) }; // W its address stored
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'm_r' can refer to what 'K05' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct K06 { K06 KR(void f_Go() { g_f = m_r.m_f; }) }; // W a part copied out
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'm_r' can refer to what 'K06' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct K07 { K07 KR(void f_Go() { g_f = m_r.f_Get(); }) }; // W what it gives copied out
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'm_r' can refer to what 'K07' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct K08 { K08 KR(void f_Go() { fg_Un(m_r); }) }; // C second line: given undeclared, not reported here yet (R126)
struct K09 { K09 KR(void f_Go() { fg_UnC(m_r); }) }; // C second line: given undeclared, to const, not reported here yet (R126)
struct K10 { K10 KR(void f_Go() { fg_Keep(m_r); }) }; // C second line: given to a keeper, not reported here yet (R126)
struct K11 { K11 KR(void f_Go() { fg_Look(m_r); fg_RunIP(m_r.m_f); }) }; // C declared harmless
struct K12 { K12 KR(CV &f_Get() { return m_r; }) }; // C second line: returned, undeclared, not reported here yet (R126)
struct K13 { K13 KR(DMibReturnsReachable() CV &f_Get() { return m_r; }) }; // C returned as declared
struct K14 { K14 KR(CV f_Get() { return m_r; }) }; // C second line: returned by value, not reported here yet (R126)
struct K15 { K15 KR(void f_Go() { throw m_r; }) }; // C second line: thrown, not reported here yet (R126)
struct K16 { K16 KR(void f_Go() { [this] { g_V = m_r; }(); }) }; // W in a closure
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'm_r' can refer to what 'K16' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct K17 { K17 KR(void f_Go() { CV &r = m_r; g_V = r; }) }; // W by another name
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'm_r' can refer to what 'K17' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct K18 { K18 KR(void f_Go() { CV v = m_r; v.f_Run(); }) }; // C a local copy that is run
struct K19 { K19 KR(void f_Go() { CFo f = m_r.f_GetC(); f(); }) }; // C a local copy that is run
struct K20 { void f_Keep(DMibKeepsArgument CV &_r) { m_p = &_r; } CV *m_p = nullptr; void f_Drop() { m_p = nullptr; } ~K20() { if (m_p) g_V = *m_p; } }; // W bound by a member function
// CHECK-MESSAGES: :[[@LINE-1]]:143: warning: 'm_p' can refer to what 'K20' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct K21 { K21(CV &_r) : m_r(_r) {} CV &m_r; ~K21() { g_V = m_r; } }; // C nothing of it is declared: reported where it is given
struct K22 { K22 KR(~K22();) }; // C no body
struct K23b { K23b(DMibKeepsArgument CV &_r) : m_r(_r) {} CV &m_r; }; struct K23 : K23b { using K23b::K23b; void f_Go() { g_V = m_r; } }; // W a base's member
// CHECK-MESSAGES: :[[@LINE-1]]:129: warning: 'm_r' can refer to what 'K23' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
template <typename T> struct TK { TK(DMibKeepsArgument T &_r) : m_r(_r) {} T &m_r; ~TK() { g_V = m_r; } }; void fg_TK() { CV v; TK<CV> k(v); } // W a template
// CHECK-MESSAGES: :[[@LINE-1]]:98: warning: 'm_r' can refer to what 'TK<CV>' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a pa{{.*}}
struct K25 { K25 KR(void f_Go(K25 &_o) { g_V = _o.m_r; }) }; // W another object's
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'm_r' can refer to what 'K25' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct K26 { K26 KR(void f_Go() { m_r = CV(); m_r.f_Insert([] {}); }) }; // C put into it
struct K27 { K27 KR(void f_Go() { m_r.f_Link(g_V); }) }; // W linked to a global
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'm_r' can refer to what 'K27' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct K28 { K28 KR(void f_Go(CV &_o) { _o = m_r; }) }; // C second line: into a parameter, not reported here yet (R126)
struct K29 { K29 KR(CV m_Old; ~K29() { m_r = m_Old; }) }; // C written into what it refers to
struct K30 { K30(DMibKeepsArgument CV *_p) : m_p(_p) {} CV *m_p; K30 &operator++() { m_p = m_p + 1; ++m_p; return *this; } }; // C the pointer moved on in its own member
struct K31 { K31 KR(void f_Go() { static CV s_V = m_r; s_V.f_Run(); }) }; // W a static of the function
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'm_r' can refer to what 'K31' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct K32 { static CV ms_V; K32 KR(void f_Go() { ms_V = m_r; }) }; // W a static member
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'm_r' can refer to what 'K32' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct K33 { K33 KR(void f_Go() { thread_local CV *s_p; s_p = &m_r; (void)s_p; }) }; // W a thread_local
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: 'm_r' can refer to what 'K33' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct K34 { K34 KR(void f_Go() { g_n = m_r.m_n; g_n += m_r.m_n; }) }; // C a number
struct CHas { CV m_V; CV *m_p; }; inline CHas g_Has; inline CHas g_aHas[2];
struct K35 { K35 KR(void f_Go() { g_Has.m_V = m_r; }) }; // W a part of a global
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'm_r' can refer to what 'K35' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct K36 { K36 KR(void f_Go() { g_aHas[1].m_p = &m_r; }) }; // W an element of one
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'm_r' can refer to what 'K36' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct K37 { CV m_Own; K37 KR(void f_Go() { g_V = m_Own; }) }; // W its own member can hold what it was given
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'm_Own' can refer to what 'K37' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a par{{.*}}
