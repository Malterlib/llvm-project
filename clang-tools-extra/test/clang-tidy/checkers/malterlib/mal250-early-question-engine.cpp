// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// The flow engine asks each root first whether anything a rule can speak of is in its code (CQuietRoots), and doesn't lower one in which nothing is. One body for each of its conditions, as empty as it can be, that a rule reports. (W: reported. C: not.)
#include "malterlib-actor-phase.h"
#define SS DMibStaticStorage
#define SC [[clang::annotate("malterlib-set-in-constructor")]]
typedef __SIZE_TYPE__ size_t; extern "C" void *memcpy(void *, void const *, size_t);
struct CS { SS char const *m_p = ""; int m_n = 0; }; struct CO { CS m_s; }; struct CDr : CS {}; inline CS g_s; SS inline char const *g_p; char const *g_pAny; CS &fg_S(); void fg_T(SS char const *_p); struct CC { CC(SS char const *_p); };
struct CF { SC int m_f = 0; int m_o = 0; int const m_c = 0; }; struct CG { SC int m_f = 0; }; struct CH { CG m_g; }; inline CF g_f; int g_n;
// Nothing of a rule's.
void c01(char const *_p) { g_pAny = _p; } // C
int c02(CF const &_a) { return _a.m_o; } // C
// A declaration that carries the annotation is named: a variable, a member, what a call gives, a parameter of what is called, constructed or given.
void s01(char const *_p) { g_p = _p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable of static storage duration is, or null [malterlib-actor-phase]
void s02(char const *_p) { g_s.m_p = _p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable of static storage duration is, or null [malterlib-actor-phase]
void s03(char const *_p) { fg_S().m_p = _p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable of static storage duration is, or null [malterlib-actor-phase]
void s04(char const *_p) { fg_T(_p); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable of static storage duration is, or null [malterlib-actor-phase]
void s05(char const *_p) { CC{_p}; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable of static storage duration is, or null [malterlib-actor-phase]
CC s06(char const *_p) { return _p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable of static storage duration is, or null [malterlib-actor-phase]
struct CT07 : CC { using CC::CC; }; void s07(char const *_p) { CT07 x(_p); } // W an inherited constructor
// CHECK-MESSAGES: :[[@LINE-1]]:71: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable of static storage duration is, or null [malterlib-actor-phase]
struct CT08 { CC m_c; CT08(char const *_p) : m_c(_p) {} }; // W a member initializer
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable of static storage duration is, or null [malterlib-actor-phase]
char const **s09() { return &g_p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here where what it is set to can't be told [malterlib-actor-phase]
auto s10() { return &fg_T; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: a pointer to 'fg_T', which has a parameter declared to point to what has static storage duration (DMibStaticStorage), can call it with what isn't verified to be so; call it directly [malterlib-actor-phase]
void s11(char const *_p) { SS static char const *s_p = _p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 's_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable of static storage duration is, or null [malterlib-actor-phase]
void s12(char const *_p) { for (SS char const *p = _p; p;) break; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable of static storage duration is, or null [malterlib-actor-phase]
struct CB13 { virtual void f_V(char const *_p) = 0; }; struct CO13 final : CB13 { void f_V(SS char const *_p) override; }; void s13(CO13 &_v, char const *_p) { _v.f_V(_p); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:107: warning: '_p' of 'f_V' isn't declared to point to what has static storage duration (DMibStaticStorage) as the same parameter of 'f_V', which it overrides, is; declare them the same [malterlib-actor-phase]
// CHECK-MESSAGES: :[[@LINE-2]]:168: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable of static storage duration is, or null [malterlib-actor-phase]
void s14(char const *_p) { auto &[p, n] = g_s; p = _p; } // W a structured binding
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable of static storage duration is, or null [malterlib-actor-phase]
// What a constant designates.
constexpr char const **gc_pp = &g_p; void k01(char const *_p) { *gc_pp = _p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here where what it is set to can't be told [malterlib-actor-phase]
// CHECK-MESSAGES: :[[@LINE-2]]:74: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable of static storage duration is, or null [malterlib-actor-phase]
constexpr CS *gc_ps = &g_s; void k02(char const *_p) { gc_ps->m_p = _p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable of static storage duration is, or null [malterlib-actor-phase]
struct CK { char const **m_pp; }; constexpr CK gc_k{&g_p}; void k03(char const *_p) { *gc_k.m_pp = _p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here where what it is set to can't be told [malterlib-actor-phase]
constexpr char const **gc_a[2] = {&g_p, nullptr}; void k04(char const *_p) { *gc_a[0] = _p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here where what it is set to can't be told [malterlib-actor-phase]
template <char const **t_P> void fg_TP(char const *_p) { *t_P = _p; } void k05(char const *_p) { fg_TP<&g_p>(_p); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable of static storage duration is, or null [malterlib-actor-phase]
// CHECK-MESSAGES: :[[@LINE-2]]:104: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here where what it is set to can't be told [malterlib-actor-phase]
void k06(char const *_p) { g_s.*&CS::m_p = _p; } // W a pointer to a member
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: a pointer to 'm_p', a member declared to point to what has static storage duration (DMibStaticStorage), is taken here, through which what may not be can be put in it or its slot given away; use the member directly [malterlib-actor-phase]
// CHECK-MESSAGES: :[[@LINE-2]]:44: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable of static storage duration is, or null [malterlib-actor-phase]
char const *&g_r = g_p; void k07(char const *_p) { g_r = _p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here where what it is set to can't be told [malterlib-actor-phase]
// An object that holds one is made or copied.
void o01(char const *_p) { g_s = CS{_p}; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable of static storage duration is, or null [malterlib-actor-phase]
CO o02(char const *_p) { return {{_p}}; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable of static storage duration is, or null [malterlib-actor-phase]
void o03() { char b[2]; CO x; x.m_s.m_p = b; CO y = x; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable of static storage duration is, or null [malterlib-actor-phase]
// A member that never changes, or an object that holds one, is changed.
void f01() { g_f.m_f = 1; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'm_f' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in 'f01', or given where it can be; change it only in a constructor or the destructor of 'CF', of the object it makes or ends, and use it elsewhere as if it were const [malterlib-actor-phase]
int *f02() { return &g_f.m_f; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'm_f' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in 'f02', or given where it can be; change it only in a constructor or the destructor of 'CF', of the object it makes or ends, and use it elsewhere as if it were const [malterlib-actor-phase]
void f03(CG &_a, CG const &_b) { _a = _b; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'm_f' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in 'f03', where what holds it is replaced or moved from by its defaulted operation, a swap or an exchange; change it only in a constructor or the destructor of 'CG' [malterlib-actor-phase]
void f04(CH &_a, CH const &_b) { _a = _b; } // W a level further
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'm_f' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in 'f04', where what holds it is replaced or moved from by its defaulted operation, a swap or an exchange; change it only in a constructor or the destructor of 'CG' [malterlib-actor-phase]
void f05() { const_cast<int &>(g_f.m_c) = 1; } // W const taken away
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'm_c' is const, which coroutines rely on to keep what they look up in it across suspensions, but its const is cast away and it is changed here in 'f05' [malterlib-actor-phase]
void f06() { (int &)g_f.m_c = 1; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'm_c' is const, which coroutines rely on to keep what they look up in it across suspensions, but its const is cast away and it is changed here in 'f06' [malterlib-actor-phase]
void f07() { *(int *)&g_f.m_c = 1; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'm_c' is const, which coroutines rely on to keep what they look up in it across suspensions, but its const is cast away and it is changed here in 'f07' [malterlib-actor-phase]
// What a closure captures, which another root's solve is told.
void q01(char const *_p) { [p = _p] { g_p = p; }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable of static storage duration is, or null [malterlib-actor-phase]
void q02(char const *_p) { auto f = [p = _p] { return p; }; auto g = f; g_p = g(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:79: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable of static storage duration is, or null [malterlib-actor-phase]
// The entries of a collection.
struct CEntry { int m_Value = 0; CIntrusiveTestLink m_TestLink; }; using namespace NMib::NContainer;
struct CApp : CPhaseActor {
  DMibActorEntries(Destroy) TCMap<int, CEntry> mp_Pool; DMibActorEntriesOf(mp_Pool) CEntry *mp_pCur = nullptr; static inline CEntry *ms_p;
  void g01(CEntry *_p) { mp_pCur = _p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not be one; give it only an entry of 'mp_Pool', or null [malterlib-actor-phase]
  void g04(int _n) { auto &E = mp_Pool[_n]; mp_Pool.f_Clear(); E.m_Value = 1; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'mp_Pool' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a) [malterlib-actor-phase]
};
