// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// Only declared. The fourth reviewer's: classes that say themselves that they keep what they are given, of any type; right programs beside.
#include "malterlib-actor-phase.h"
#include "malterlib-not-given-back.h"
#ifdef SEEN
#define B(...) __VA_ARGS__
#define I(...) : __VA_ARGS__ {}
#else
#define B(...) ;
#define I(...) ;
#endif
#define KA DMibKeepsArgument
inline void *operator new(__SIZE_TYPE__, void *p) noexcept { return p; }
#define SF(K) K(); K(K const &); K &operator = (K const &);
#define ST template <typename T> void f_Set(KA T const &_t);
struct CHb { virtual ~CHb(); }; struct CPlB { int m_k; }; struct CInc; template <typename T> struct TCSt { alignas(8) char m_a[24]; int m_i; };
struct H01 { SF(H01) ST void *m_p; }; struct H02 { SF(H02) ST CPlB *m_p; }; struct H03b { void *m_p; }; struct H03 : H03b { SF(H03) ST int m_i; }; struct H04 { SF(H04) ST union { void *m_p; long m_l; }; }; struct H05i { void *m_p; int m_i; }; struct H05 { SF(H05) ST H05i m_In; }; struct H06 { SF(H06) ST TCSt<int> m_S; }; struct H07 { SF(H07) ST long m_l; int m_i; }; struct H08 { SF(H08) ST union { char m_a[24]; long m_l; }; }; struct H09b { char m_a[24]; }; struct H09 : H09b { SF(H09) ST int m_i; }; struct H10 { SF(H10) ST CPlB *m_p; void (*m_pfRun)(void *); }; struct H11 { SF(H11) ST CInc *m_p; }; struct H12 { SF(H12) ST CHb &f_Get(); CPlB m_In; }; struct H13 { SF(H13) ST char *m_pBuf; }; struct H14 { SF(H14) ST long double m_ld; }; struct H15 { SF(H15) ST char m_a[2][16]; }; struct H16b { template <typename T> void f_Set(KA T const &_t); int m_z; }; struct H16 : H16b { SF(H16) char m_a[32]; }; struct H17 { SF(H17) template <typename... T> void f_Set(KA T const &..._t); char m_a[32]; }; struct H18 { SF(H18) template <typename T> void f_Set(KA T *_t); char m_a[32]; }; struct H19 { SF(H19) void f_Set(KA auto const &_t); char m_a[32]; }; struct H20 { SF(H20) template <typename T> H20(KA T const &_t); template <typename T> void f_Set(T const &_t); char m_a[32]; }; template <int n> struct TCBuf { char m_a[n]; }; struct H21 { SF(H21) ST TCBuf<32> m_B; }; struct H22 { SF(H22) ST _Complex double m_c; }; typedef float V4 __attribute__((vector_size(32))); struct H23 { SF(H23) ST V4 m_v; }; struct H24 { SF(H24) ST CPlB m_a[8]; }; struct H25 { SF(H25) ST int *m_a[4]; }; struct H26 { SF(H26) ST __UINTPTR_TYPE__ m_h; };
#define HO(N) inline H##N g_H##N; struct R##N { H##N m_f; template <typename F> void s(KA F const &_f) B({ m_f.f_Set(_f); }) \
 void o() { g_H##N = m_f; } }; inline void R##N##_u() { int L = 0; R##N k; k.s([&] { ++L; }); k.o(); }
HO(01) // W void pointer
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'm_f' can refer to what 'R01' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
HO(02) // W a pointer to a plain class
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'm_f' can refer to what 'R02' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
HO(03) // W a void pointer in a base
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'm_f' can refer to what 'R03' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
HO(04) // W in a union
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'm_f' can refer to what 'R04' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
HO(05) // W in a member of another class
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'm_f' can refer to what 'R05' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
HO(06) // W a char buffer in a member of another class
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'm_f' can refer to what 'R06' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
HO(07) // W numbers alone
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'm_f' can refer to what 'R07' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
HO(08) // W a char buffer in a union
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'm_f' can refer to what 'R08' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
HO(09) // W a char buffer in a base
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'm_f' can refer to what 'R09' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
HO(10) // W a pointer to a plain class and a function pointer
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'm_f' can refer to what 'R10' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
HO(11) // W a pointer to an incomplete class
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'm_f' can refer to what 'R11' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
HO(12) // W a plain member
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'm_f' can refer to what 'R12' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
HO(13) // W a char pointer
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'm_f' can refer to what 'R13' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
HO(14) // W one wide number
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'm_f' can refer to what 'R14' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
HO(15) // W an array of arrays
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'm_f' can refer to what 'R15' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
HO(16) // W the setter in a base
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'm_f' can refer to what 'R16' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
HO(17) // W a pack
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'm_f' can refer to what 'R17' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
inline H18 g_H18; struct R18 { H18 m_f; template <typename F> void s(KA F *_f) B({ m_f.f_Set(_f); }) void o() { g_H18 = m_f; } }; struct CLc { int *m_p; void operator () () const; }; inline void R18_u(CLc *p) { R18 k; k.s(p); k.o(); } // W a pointer to any type
// CHECK-MESSAGES: :[[@LINE-1]]:121: warning: 'm_f' can refer to what 'R18' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
HO(19) // W an auto parameter
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'm_f' can refer to what 'R19' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
HO(20) // W a constructor that keeps
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'm_f' can refer to what 'R20' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
HO(21) // W a buffer template of another class
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'm_f' can refer to what 'R21' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
HO(22) // W a complex number
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'm_f' can refer to what 'R22' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
HO(23) // W a vector
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'm_f' can refer to what 'R23' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
HO(24) // W an array of plain classes
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'm_f' can refer to what 'R24' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
HO(25) // W an array of int pointers
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'm_f' can refer to what 'R25' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
HO(26) // W a handle
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'm_f' can refer to what 'R26' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
struct CItf { virtual void f_Go(); virtual ~CItf(); }; struct CFo { CFo(); template <typename F> CFo(KA F const &_f); CFo(CFo const &); CFo &operator = (CFo const &); void operator () () const; void *m_p; }; struct CV { CFo m_f; }; inline CItf *g_pI; inline CFo g_f; struct CImp : CItf { int m_n; }; inline int g_n; void fg_Use(DMibNotGivenBack CItf &_i); struct COwnI { CItf *m_p; };
struct S01 { CItf &m_r; CV *m_p; S01(CItf &_i, KA CV &_v) I(m_r(_i), m_p(&_v)) void o() { m_r.f_Go(); } }; // C an interface by reference, only called
struct S02 { CItf &m_r; CV *m_p; S02(CItf &_i, KA CV &_v) I(m_r(_i), m_p(&_v)) void o() { fg_Use(m_r); } }; // C lent
struct S03 { CItf &m_r; CV *m_p; S03(CItf &_i, KA CV &_v) I(m_r(_i), m_p(&_v)) void o() { CItf &l = m_r; l.f_Go(); } }; // C a local name
struct S04 { CItf &m_r; CV *m_p; S04(CItf &_i, KA CV &_v) I(m_r(_i), m_p(&_v)) void o() { g_pI = &m_r; } }; // W known false, by the type: another member, given out
// CHECK-MESSAGES: :[[@LINE-1]]:98: warning: 'm_r' can refer to what 'S04' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
struct S05 { CItf &m_r; CV *m_p; S05(CItf &_i, DMibKeepsArgumentIn(m_p) CV &_v) I(m_r(_i), m_p(&_v)) void o() { g_pI = &m_r; } }; // C the same, the member named
struct S06 { CItf &m_r; S06(CItf &_i) I(m_r(_i)) void o() { g_pI = &m_r; } }; // C nothing declared kept
struct S07 { CItf &m_r; CV *m_p; S07(CItf &_i, KA CV &_v) I(m_r(_i), m_p(&_v)) CItf &f_Get() { return m_r; } }; // C given back
struct S08 { CItf &m_r; int m_n; S08(CItf &_i, KA int const &_n) I(m_r(_i), m_n(_n)) void o() { g_pI = &m_r; } }; // C only a number kept
struct S09 { CV *m_p; S09(CItf &_i, KA CV &_v) I(m_p(&_v)) void o(CItf &_x) { g_pI = &_x; } }; // C a parameter
struct S10 { CV *m_p; S10(KA CV &_v) I(m_p(&_v)) void o() { extern CItf &g_rI; g_pI = &g_rI; } }; // C a global
struct S11 { CImp m_I; CV *m_p; S11(KA CV &_v) I(m_p(&_v)) void o() { g_n = m_I.m_n; } }; // C a number of an object with an interface
struct S12 { CItf &m_r; CV *m_p; S12(CItf &_i, KA CV &_v) I(m_r(_i), m_p(&_v)) void o() { if (&m_r == g_pI) ++g_n; bool b = dynamic_cast<CImp *>(&m_r) != nullptr; (void)b; } }; // C compared
template <typename T> struct TCCont { T *m_pE; int m_n; int m_aStat[2]; void f_Insert(KA T const &_t); T &operator [] (int); }; inline TCCont<int> g_Cn; inline TCCont<CImp> g_Ci;
struct S13 { TCCont<int> m_C; CV *m_p; S13(KA CV &_v) I(m_p(&_v)) void o() { g_Cn = m_C; } }; // C a container of numbers beside, with an array of numbers
struct CReg { int m_aIds[4]; int m_n; template <typename T> void f_Log(T const &_t); }; inline CReg g_Rg; struct S14 { CReg m_R; CV *m_p; S14(KA CV &_v) I(m_p(&_v)) void o() { g_Rg = m_R; } }; // C an array of numbers, nothing kept
struct CText { char m_a[32]; template <typename T> CText(T const &_t); CText(); }; inline CText g_Tx; struct S15 { CText m_T; CV *m_p; S15(KA CV &_v) I(m_p(&_v)) void o() { g_Tx = m_T; } }; // C a text
struct CNm { char m_a[32]; int m_n; void f_Name(KA int const &_n); }; inline CNm g_Nm; struct S16 { CNm m_T; CV *m_p; S16(KA CV &_v) I(m_p(&_v)) void o() { g_Nm = m_T; } }; // C keeps a number only
struct S17 { CV *m_p; CV *m_q; void s(DMibKeepsArgumentIn(m_p) CV &_v, bool b) { m_p = b ? &_v : m_q; } }; // C the conditional into the named one
struct S18 { CV *m_a[2]; void s(DMibKeepsArgumentIn(m_a) CV &_v) { m_a[0] = m_a[1] = &_v; } }; // C the named array
struct S19 { CV *m_p; int m_a[2]; void s(DMibKeepsArgumentIn(m_p) CV &_v) { m_a[0] = (m_p = &_v) ? 1 : 0; } }; // C a number in an array
struct S20 { CV *m_p; CV *m_q; void s(DMibKeepsArgumentIn(m_p) CV *_p) { m_q = (m_p = _p, nullptr); } }; // C the last of a list is null
