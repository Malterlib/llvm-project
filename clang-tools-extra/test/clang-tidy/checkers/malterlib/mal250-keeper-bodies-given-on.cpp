// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// What a class keeps given to a function of a global, or beside one, stores nothing by its form or a declaration (R126). W: reported, C: clean.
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
struct CLog { void f_Write(CStr2 const &_s); void f_Conf(CConf const &_c); void f_CV(CV const &_v); CLog &operator << (CStr2 const &_s); void f_Remove(CV &_v); bool f_Has(CV const &_v); }; inline CLog g_Log; CLog &fg_Log(); void fg_Remove(CLog &_l, CV const &_v); struct CScope { CScope(CV &_o, CV const &_v); ~CScope(); };
#define KEEPS CFo m_f; void f_On(KA CFo &&_f) { m_f = static_cast<CFo &&>(_f); }
struct H01 { KEEPS CStr2 m_s; void f_G() { g_Log.f_Write(m_s); } }; // C logs its name
struct H02 { KEEPS CStr2 m_s; void f_G() { g_Log << m_s; } }; // C logs its name by an operator
struct H03 { KEEPS CStr2 m_s; void f_G() { fg_Log() << m_s; } }; // C by a logger a call gives
struct H04 { KEEPS CConf m_c; void f_G() { g_Log.f_Conf(m_c); } }; // C gives its configuration to a global
struct H05 { CV &m_r; H05(KA CV &_r) : m_r(_r) {} void f_G() { g_Log.f_Remove(m_r); } }; // C unregisters what it keeps: given on (second line)
struct H06 { CV &m_r; H06(KA CV &_r) : m_r(_r) {} void f_G() { if (g_Log.f_Has(m_r)) ++g_n; } }; // C asks a global about it
struct H07 { CV &m_r; H07(KA CV &_r) : m_r(_r) {} void f_G() { fg_Remove(g_Log, m_r); } }; // C a free function on a global
struct H08 { CV &m_r; H08(KA CV &_r) : m_r(_r) {} void f_G() { CScope S(g_V, m_r); } }; // C second line: given on, undeclared (R126)
struct H09 { CV &m_r; H09(KA CV &_r) : m_r(_r) {} void f_G() { g_Log.f_CV(m_r); } }; // C to const, undeclared, on a global: given on
