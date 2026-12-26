// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// The members that can hold what a class is given to keep are asked: by their types. W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
#include "malterlib-not-given-back.h"
#include "malterlib-concurrency.h"
struct CD { int m_V = 0; ~CD(); }; struct CFo { CFo(); template <typename F> CFo(DMibKeepsArgument F &&_f) : m_p(new auto(_f)) {} CFo(CFo const &); CFo(CFo &&); CFo(CFo &); CFo &operator = (CFo const &); ~CFo(); void operator () () const; void *m_p; };
struct CV { CFo m_f; int m_n = 0; bool operator == (CV const &_o) const; CV(); CV(DMibKeepsArgument CFo &&_f); CV(CV const &); CV &operator = (CV const &); ~CV(); void f_Insert(DMibKeepsArgument CFo &&_f); void f_Run(); CFo &f_Get(); CFo *f_Ptr(); template <typename F> void f_ForEach(F &&_f) { _f(m_f); } };
extern bool g_b; inline CV g_V; inline CV *g_pV; inline CFo g_f; inline int g_n; struct CP { CFo m_f; int m_n = 0; }; struct CP2 { CP m_P; int m_k = 0; }; inline CP g_P; inline CP2 g_P2; void fg_Take(CV &&); void fg_Swap2(CV &, CV &);
void fg_UndC(CV const &_v); void fg_Und(CV &_v); int fg_NGB(DMibNotGivenBack CV const &_v); int fg_NGBm(DMibNotGivenBack CV &_v); template <typename T> struct TCRefW { T *m_p; TCRefW(T *_p) : m_p(_p) {} T &operator * () const { return *m_p; } T *operator -> () const { return m_p; } }; struct CPl { CV *m_p = nullptr; };
#define KA DMibKeepsArgument
struct CStr2 { char *m_p; int m_n; CStr2(); CStr2(CStr2 const &); CStr2 &operator = (CStr2 const &); }; struct CConf { CStr2 m_Name; int m_n; }; struct CCb2 { CFo m_f; int m_n; }; inline CStr2 g_Str; inline CConf g_Conf; inline CCb2 g_Cb; inline TCRefW<CConf> *g_pW; void fg_Two(CV &_a, CV const &_b); void fg_TwoC(CV const &_a, CV const &_b); void fg_TwoP(CV *_a, CV *_b); void fg_Mix(CV const &_a, CV &_b); CV fg_Join(CV const &_a, CV const &_b);
#define USE(K) void K##_u() { CD L; CV C; K g(C); INS; }
#define USES(K) void K##_u() { CD L; CV C; K g; g.f_Set(C); INS; }
#define F [&] { (void)L; }
#define INS C.f_Insert(F)
inline thread_local CV t_V; inline CV g_aV[2]; struct CGl { CV m_v; CV *m_p; CFo m_f; void f_Set(KA CV const &_v); static CV ms_v; static CV *ms_p; }; inline CGl g_Gl; inline CV *g_apV[2]; CGl &fg_Gl(); CV &fg_GV(); inline CV &g_rV = g_V; void fg_Swap(CV &, CV &); void fg_KeepV(KA CV const &_v); template <typename T> void fg_Assign(T &_o, T const &_v) { _o = _v; }
#define R(N) CV &m_r; N(KA CV &_r) : m_r(_r) {}
#define PT(N) CV *m_p; N(KA CV &_r) : m_p(&_r) {}
struct F01 { CV m_Conf; F01(KA CFo &&_f); void f_Def() { g_V = m_Conf; } }; // W the constructor isn't seen: a member that can hold it
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: 'm_Conf' can refer to what 'F01' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a pa{{.*}}
struct F02 { CFo m_f; CV m_Conf; void f_On(KA CFo &&_f) { m_f = static_cast<CFo &&>(_f); } void f_Def() { g_V = m_Conf; } }; // W known false, by the type: a keeping setter for another member
// CHECK-MESSAGES: :[[@LINE-1]]:113: warning: 'm_Conf' can refer to what 'F02' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is{{.*}}
struct F03 { CFo m_f; CConf m_Conf; void f_On(KA CFo &&_f) { m_f = static_cast<CFo &&>(_f); } void f_Def() { g_Conf = m_Conf; } }; // C a configuration of strings and numbers
struct F04 { CFo m_f; CStr2 m_s; void f_On(KA CFo &&_f) { m_f = static_cast<CFo &&>(_f); } void f_Def() { g_Str = m_s; } }; // C a string class
struct F05 { CFo m_f; int m_n; void f_On(KA CFo &&_f) { m_f = static_cast<CFo &&>(_f); } void f_Def() { g_n = m_n; } }; // C a number
struct F06 { CV *m_pParent; CFo m_f; void f_On(KA CFo &&_f) { m_f = static_cast<CFo &&>(_f); } void f_Act() { g_pV = m_pParent; } }; // W known false, by the type: an unrelated pointer made active
// CHECK-MESSAGES: :[[@LINE-1]]:118: warning: 'm_pParent' can refer to what 'F06' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds{{.*}}
struct F07 { CFo m_f; void f_On(KA CFo &&_f) { m_f = static_cast<CFo &&>(_f); } void f_Def() { g_f = m_f; } }; // W what it was given itself
// CHECK-MESSAGES: :[[@LINE-1]]:102: warning: 'm_f' can refer to what 'F07' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct F08 { CV *m_pNext = nullptr; CFo m_f; void f_On(KA CFo &&_f) { m_f = static_cast<CFo &&>(_f); } void f_Pop() { g_apV[0] = m_pNext; } }; // W known false, by the type: a list of its own
// CHECK-MESSAGES: :[[@LINE-1]]:130: warning: 'm_pNext' can refer to what 'F08' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds i{{.*}}
struct F09 { CV m_v; F09(KA CV const &_v) : m_v(_v) {} void f_Def() { g_V = m_v; } }; // W a copy it was made with
// CHECK-MESSAGES: :[[@LINE-1]]:77: warning: 'm_v' can refer to what 'F09' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct F10 { CV &m_r; int m_n; F10(KA CV &_r) : m_r(_r), m_n(1) {} void f_Log() { g_Gl.m_v.m_n = m_n; } }; // C a number of it into a global
struct F11 { CV &m_r; F11(KA CV &_r) : m_r(_r) {} void f_G() { fg_Two(g_V, m_r); } }; // W given on beside a global that is given changeably (R215 (b))
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'm_r' can refer to what 'F11' is given to keep only as long as the object lives {{.*}}
struct F12 { CV &m_r; F12(KA CV &_r) : m_r(_r) {} void f_G() { fg_TwoC(g_V, m_r); } }; // C beside a global to const
struct F13 { CV &m_r; F13(KA CV &_r) : m_r(_r) {} void f_G() { fg_TwoP(&g_V, &m_r); } }; // W given on beside a global that is given changeably (R215 (b))
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'm_r' can refer to what 'F13' is given to keep only as long as the object lives {{.*}}
struct F14 { CV &m_r; F14(KA CV &_r) : m_r(_r) {} void f_G() { fg_Mix(g_V, m_r); } }; // C a global to const written into it
struct F15 { CV &m_r; F15(KA CV &_r) : m_r(_r) {} void f_G() { g_V = fg_Join(g_V, m_r); } }; // C second line: the result of an undeclared call
struct F16 { CV &m_r; F16(KA CV &_r) : m_r(_r) {} void f_G() { g_V.f_Run(); m_r.f_Run(); g_n = m_r.m_n + g_V.m_n; } }; // C both only run
struct F17 { CV &m_r; F17(KA CV &_r) : m_r(_r) {} void f_G() { g_b = m_r == g_V; } }; // C compared with a global
struct F18 { CV &m_r; F18(KA CV &_r) : m_r(_r) {} void f_G() { m_r = g_V; g_V.f_Run(); } }; // C a global copied into it
struct F19 { static CV ms_Def; CV m_c; void f_On(KA CFo &&_f); void f_R() { m_c = ms_Def; } }; // C reset from a static
struct F20 { static F20 *ms_pInst; CV m_c; void f_On(KA CFo &&_f); void f_R() { ms_pInst = this; } }; // C itself made the instance
struct F21 { CV m_c; void f_On(KA CFo &&_f); void f_R() { static CV const *s_pLast = nullptr; s_pLast = &m_c; (void)s_pLast; } }; // W the function isn't seen: a member that can hold it
// CHECK-MESSAGES: :[[@LINE-1]]:105: warning: 'm_c' can refer to what 'F21' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct F22 { DMibStaticStorage CV *m_pS; CFo m_f; void f_On(KA CFo &&_f); void f_R() { g_pV = m_pS; } }; // W known false, by the type: the store: declared static storage (what is reported: it has no initializer)
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'm_pS' is declared to point to what has static storage duration (DMibStaticStorage), but has no default member initialize{{.*}}
struct F23 { CConf *m_pC; CFo m_f; void f_On(KA CFo &&_f); void f_R() { static CConf *s_p; s_p = m_pC; (void)s_p; } }; // C a pointer to a configuration
struct G01b { CFo m_f; void f_On(KA CFo &&_f); }; struct G01 : G01b { CV m_Conf; void f_Def() { g_V = m_Conf; } }; // C the base keeps, the derived one's own member
struct G02b { CV m_Conf; void f_Def() { g_V = m_Conf; } }; struct G02 : G02b { CFo m_f; void f_On(KA CFo &&_f); }; // C the derived one keeps, the base's own
template <typename T> struct TG3 { T m_v; T *m_p; void f_Set(KA T const &_v) { m_v = _v; } void f_Out() { m_p = &m_v; } static T ms_Last; void f_L() { ms_Last = m_v; } }; template struct TG3<int>; template struct TG3<CV>; // W for CV
// CHECK-MESSAGES: :[[@LINE-1]]:162: warning: 'm_v' can refer to what 'TG3<CV>' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a p{{.*}}
struct G04 { CV &m_r; G04(KA CV &_r) : m_r(_r) {} DMibUnverified void f_L() { g_V = m_r; } }; // C unverified
