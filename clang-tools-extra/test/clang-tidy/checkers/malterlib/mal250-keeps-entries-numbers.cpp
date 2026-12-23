// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -fblocks -I %S/Inputs

// DMibKeepsEntries on a parameter: the numbers of such a container and of its entries. W: reported; C: clean.
// ended, also not later by other code. CONTENT: nothing that can hold or lead to something gets out of an entry, but into the
// function's own result, or to what it is given to run in place or before its completion (R259, R260, R271). W: reported; C: clean.
#include "malterlib-runs-in-place.h"
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency; using namespace NMib::NContainer; bool fg_B(); namespace std { template <typename T> struct remove_reference { using type = T; }; template <typename T> struct remove_reference<T &> { using type = T; }; template <typename T> struct remove_reference<T &&> { using type = T; }; template <typename T> constexpr typename remove_reference<T>::type &&move(T &&_v) noexcept { return static_cast<typename remove_reference<T>::type &&>(_v); } }
#ifndef DMibRunsGivenFunctionBeforeCompletion
#define DMibRunsGivenFunctionBeforeCompletion [[clang::annotate("malterlib-runs-given-function-before-completion")]]
#endif
#ifndef DMibUnverified
#define DMibUnverified [[clang::annotate("malterlib-unverified")]]
#endif
#define KEEPS DMibKeepsEntries
struct CE { int m_V; int *m_p; void f_Do(); int f_Get() const; }; using CM = TCMap<int, CE>; using CN = TCMap<int, int>; using CS = TCMap<int, NMib::NStr::CStr>; using CW = TCMap<int, unsigned long>; using CV = TCVector<CE>;
inline CM g_M; inline CE g_E; inline int g_n; inline unsigned long g_w; inline NMib::NStr::CStr g_s; inline CE *g_pE; inline CM *g_pM; inline int *g_pn; inline CV g_V;
template <typename F> void fg_Run(DMibRunsGivenFunctionInPlace F &&_f) { _f(); } template <typename F> void fg_Later(F &&_f) { } void fg_Take(CE &&_e); void fg_TakeC(CE const &_e); void fg_X(CM &_m); void fg_XC(CM const &_m); void fg_KE(KEEPS CM &_m); void fg_XE(CE &_e); void fg_Num(int);
#include "malterlib-not-given-back.h"
namespace std { template <typename T> void swap(T &, T &) noexcept; } inline void *operator new(__SIZE_TYPE__, void *_p) noexcept { return _p; }
using CIt = CM::CIterator; struct CDm : CM { int m_x; }; struct CHas { CM m_M; CE m_E; }; struct COwn { CM *m_pM; CE *m_pE; }; inline CDm g_D; void fg_Und(void *_p); void fg_ItX(CIt &_i); void fg_ItV(CIt _i); void fg_ItR(DMibRemovesEntries CIt &_i); void fg_PhE(DMibActorEntries(Destroy) CM &_m); DMibActorPhase(Destroy) void fg_PhD(DMibActorEntries(Destroy) CM &_m); void fg_Rem(DMibRemovesEntries CM &_m); void fg_Var(...); template <typename T> void fg_Swp(T &_a, T &_b); void fg_Pp(CM **_pp); void fg_RR(CM &&_m); void fg_ByV(CM _m); extern void (*g_pfX)(CM &); struct CTake { CM &m_r; CTake(CM &_m) : m_r(_m) { } ~CTake() { m_r.f_Clear(); } }; struct CTk2 { CTk2(CM &_m); }; void fg_KeA(DMibKeepsArgument CM &_m); void fg_NgM(DMibNotGivenBack CM &_m); struct CFr { void f_On(KEEPS CM &_m); void f_K() ; }; template <typename T> struct TFn { template <typename F> TFn(F); T *m_p; void operator () () const; }; inline NMib::NFunction::TCFunction<void ()> g_fn; TCUnsafeFuture<int> fg_Co(); void fg_El(CE *_p); void fg_ElC(CE const *_p); void fg_StoreC(CE const &_e); inline void fg_StoreB(CE const &_e) { g_E = _e; } struct CKeyT { int *m_p; bool operator < (CKeyT const &) const; }; using CKM = TCMap<CKeyT, int>; inline CKeyT g_K; struct CPub { int m_V; int *m_p; void f_Put() const { g_pn = m_p; } CE f_Cp() const; int *f_P() const { return m_p; } CPub &operator = (CPub const &); CPub(CPub const &); CPub(); }; using CPm = TCMap<int, CPub>; inline CPub g_Pu;
struct CVirt { virtual void f_V(KEEPS CM &_m); void f_L(CM &_m); }; struct CAbs { int m_a[4]; }; struct CFunc { NMib::NFunction::TCFunction<void ()> m_f; }; using CFm = TCMap<int, CFunc>; inline NMib::NFunction::TCFunction<void ()> g_f2; struct CNumP { double m_d; short m_s; bool m_b; char m_c[16]; }; using CNm = TCMap<int, CNumP>; inline CNumP g_N; union UU { CE *a; unsigned long b; }; template <typename T> T *fg_AddrOf(T &); extern CE g_aE[4]; struct CGl { CE *m_p; CGl(CE &_e); }; struct CGc { CE m_E; CGc(CE const &_e) : m_E(_e) { } }; inline CGc *g_pGc; void fg_Thr(); struct CCb { void f_Go(CE &_e); int f_Rd(CE const &_e) const; }; inline CCb g_Cb;

#define ENDS [[clang::annotate("malterlib-ends-argument")]]
#define MOVES [[clang::annotate("malterlib-moves-from-argument")]]
#define MAKES [[clang::annotate("malterlib-constructs-in-place")]]
void fg_EndE(ENDS CE &_e); void fg_EndP(ENDS CE *_p); void fg_MovE(MOVES CE &_e); template <typename... A> void fg_MakE(MAKES CE *_p, A &&...); namespace std { template <typename T> void destroy_at(T *_p); template <typename T, typename... A> T *construct_at(T *_p, A &&..._a); } struct CNo { int m_n; void f_Do(); ~CNo(); }; using CMn = TCMap<int, CNo>; inline CNo g_No; struct CPlN { int m_n; int f_G() const; void f_S(int); }; using CMp = TCMap<int, CPlN>; using CMpp = TCMap<int, CE *>; struct CDbl { double m_d; short m_s; bool m_b; }; using CMd = TCMap<int, CDbl>; inline CDbl g_Db; struct CGcv { int m_n; CGcv(CE const &_e); }; template <typename T> struct TOp { T m_v; TOp(T const &); }; struct CLn { CM m_M; }; 

struct CSz { int m_n; unsigned long f_Len() const; unsigned long m_nWide; }; template <typename T> struct DMibEntryContainer(T) TCV2 { DMibGivesEntry T &operator [] (int); unsigned long f_GetLen() const; bool f_IsEmpty() const; DMibGivesEntry T *begin(); DMibGivesEntry T *end(); T *f_Raw() const; }; using CV2 = TCV2<CE>; inline unsigned long g_t; template <typename T> struct TNode { T m_t; DMibReturnsPart() T &f_Value() &; DMibReturnsPart() T const &f_Value() const &; T &f_Und(); }; using CMv = TCMap<int, TNode<CE>>; using CMsz = TCMap<int, CSz>;

void f01(KEEPS CV2 &_v) { g_n = _v.f_GetLen(); } // C its length, made an int
void f02(KEEPS CV2 &_v) { g_t += _v.f_GetLen(); } // C its length, added to a global
void f03(KEEPS CV2 &_v) { g_t = _v.f_GetLen(); } // C its length, stored
void f04(KEEPS CV2 &_v) { fg_Num((int)_v.f_GetLen()); } // C its length, given
void f05(KEEPS CV2 &_v) { unsigned long n = _v.f_GetLen(); fg_Num(n); } // C by a local
void f06(KEEPS CV2 &_v) { if (_v.f_GetLen() > 2) g_n = 1; } // C tested
void f07(KEEPS CV2 &_v) { g_pE = _v.f_Raw(); } // W a pointer by a const function
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: '_v' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void f08(KEEPS CMv &_m) { g_n = _m.f_FindEqual(1)->f_Value().m_V; } // C a number behind a declared accessor that is not const
void f09(KEEPS CMv &_m) { g_E = _m.f_FindEqual(1)->f_Value(); } // W content behind it
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void f10(KEEPS CMv &_m) { g_n = _m.f_FindEqual(1)->f_Und().m_V; } // W  behind an undeclared one
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void f11(KEEPS CMsz &_m) { g_n = (int)_m.f_FindEqual(1)->f_Len(); } // C ? an entry's own wide number, made an int
void f12(KEEPS CMsz &_m) { g_t = _m.f_FindEqual(1)->m_nWide; } // W an entry's wide number
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void f13(KEEPS CMsz &_m) { g_n = (int)_m.f_FindEqual(1)->m_nWide; } // C ? the same, narrowed
void f14(KEEPS CMsz &_m) { if (_m.f_FindEqual(1)->m_nWide > 4) g_n = 1; } // C compared
