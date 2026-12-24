// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -fblocks -I %S/Inputs

// DMibKeepsEntries on a parameter: the function it is given to run, handed on to one that runs it in place. W: reported; C: clean.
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

struct CNb { int m_z; }; struct CEd : CNb { int *m_p; }; using CMe = TCMap<int, CEd>; void fg_LkB(CNb const &_b); void fg_LkI(int const &_n); CNb const &fg_IdB(CNb const &_b); inline CEd *g_pEd; int const &fg_IdI(int const &_n); inline COwn g_O; struct CNst { COwn m_o; union { CE *m_a; unsigned long m_b; }; }; struct CUn { union UI { CE *m_a; unsigned long m_b; } m_u; }; void fg_OX(COwn &_o); void fg_OC(COwn const &_o); void fg_OV(COwn _o); struct CTag { }; inline void *operator new(__SIZE_TYPE__, CTag, void *_p) noexcept { return _p; } template <typename F> decltype(auto) fg_InR(DMibRunsGivenFunctionInPlace F &&_f) { return _f(); } template <typename F> void fg_InV(DMibRunsGivenFunctionInPlace F &&_f) { _f(); } template <typename F> int fg_UndR(F &&_f) { return 0; } struct CEn2 { CE m_e; DMibReturnsPart() CE &f_At(CE &_o); DMibReturnsPart() CE &f_Self() &; DMibKeepsEntries void f_Kx(CE &_o); }; using CM2 = TCMap<int, CEn2>; template <typename T> struct TNc { T m_v; }; struct CPlx { int m_n; int *m_p; ~CPlx(); }; using CMx = TCMap<int, CPlx>; using CMV = TCMap<int, CV2>; inline CPlx g_Px; namespace std { template <typename F, typename... A> auto invoke(F &&_f, A &&..._a) -> decltype(_f(_a...)) { return _f(_a...); } }


namespace NMib::NStorage { template <typename T> struct TCUniquePointer { T *m_pT; T *operator -> () const; T &operator * () const; ~TCUniquePointer(); }; }
#ifndef DMibAddsEntry
#define DMibAddsEntry [[clang::annotate("malterlib-adds-entry")]]
#endif
#ifndef DMibGivesEntryKey
#define DMibGivesEntryKey [[clang::annotate("malterlib-gives-entry-key")]]
#endif
#define ADDS DMibAddsEntry
#define GIVES DMibGivesEntry
template <typename T> struct DMibEntryContainer(T) TCVd { T *mp_pT; TCVd(); TCVd(TCVd const &); ~TCVd(); DMibRemovesEntries DMibReturnsPart() T &f_Insert(DMibKeepsCopyOfArgument T const &_v); DMibGivesEntry DMibReturnsPart() T &operator [] (int); struct DMibEntryIterator CIterator { T *m_pC; CIterator(); CIterator(DMibKeepsEntries DMibKeepsArgument TCVd &_v); CIterator(DMibKeepsEntries DMibKeepsArgument TCVd &_v, DMibKeepsEntries DMibKeepsArgument TCVd &_w); T &operator * () const; CIterator &operator ++ (); explicit operator bool () const; KEEPS void f_Set(DMibKeepsEntries DMibKeepsArgument TCVd &_v); KEEPS void f_SetI(CIterator const &_o); }; DMibGivesEntry CIterator f_GetIterator(); DMibGivesEntry CIterator f_Of(DMibKeepsEntries DMibKeepsArgument TCVd &_o); }; using CVd = TCVd<CE *>;
#ifndef DMibUnlinksEntry
#define DMibUnlinksEntry [[clang::annotate("malterlib-unlinks-entry")]]
#endif
void fg_XM(CM &_m); struct CD1 : CM { int m_x; }; struct CVisI { virtual void f_Visit(CE &_e) = 0; CE *m_p; CE m_e; }; inline CVisI *g_pVis; struct CSink { CE *m_p; CE m_e; CE **m_pp; void f_Put(CE &_e); }; inline CSink g_Sink; struct CConv { using F = void (*)(CE &); operator F () const; };
template <typename T> struct TCIl2 { T *m_pF; };

inline NMib::NFunction::TCFunction<void (CE &)> g_Fn9;
template <typename F> void fg_MS(KEEPS CM &_m, DMibRunsGivenFunctionInPlace F &&_f, int _n = 3) { for (auto &e : _m) _f(e); }
template <typename F> void fg_Und(KEEPS CM &_m, F &&_f) { }
template <typename F> void fg_KeepsF(KEEPS CM &_m, DMibKeepsGivenFunction F &&_f) { }
template <typename F> void s1(KEEPS CM &_m, DMibRunsGivenFunctionInPlace F &&_f) { fg_MS(_m, _f); } // C handed on to one that runs it in place
template <typename F> void s2(KEEPS CM &_m, DMibRunsGivenFunctionInPlace F &&_f) { fg_MS(_m, static_cast<F &&>(_f)); } // C forwarded
template <typename F> void s3(KEEPS CM &_m, F &&_f) { fg_MS(_m, _f); } // W not declared so
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
template <typename F> void s4(KEEPS CM &_m, DMibRunsGivenFunctionInPlace F &&_f) { fg_Und(_m, _f); } // W to one that doesn't tell
// CHECK-MESSAGES: :[[@LINE-1]]:91: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
template <typename F> void s5(KEEPS CM &_m, DMibRunsGivenFunctionInPlace F &&_f) { fg_KeepsF(_m, _f); } // W to one that keeps it
// CHECK-MESSAGES: :[[@LINE-1]]:94: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
template <typename F> void s6(KEEPS CM &_m, DMibRunsGivenFunctionInPlace F &&_f) { fg_MS(_m, [&](CE &e) { _f(e); }); } // C by a closure that calls it
template <typename F> void s7(KEEPS CM &_m, DMibRunsGivenFunctionInPlace F &&_f) { fg_MS(_m, [&](CE &e) { _f(e); g_E = e; }); } // W the closure takes it out
// CHECK-MESSAGES: :[[@LINE-1]]:90: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
template <typename F> void s8(KEEPS CM &_m, DMibRunsGivenFunctionInPlace F &&_f) { fg_MS(_m, g_Fn9); } // W another function
// CHECK-MESSAGES: :[[@LINE-1]]:90: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
inline void s9(KEEPS CM &_m, DMibRunsGivenFunctionInPlace NMib::NFunction::TCFunction<void (CE &)> const &_f) { fg_MS(_m, _f); } // C a function object
inline void sa(KEEPS CM &_m, DMibRunsGivenFunctionInPlace NMib::NFunction::TCFunction<void (CE &)> &_f) { _f = g_Fn9; fg_MS(_m, _f); } // W given another first
// CHECK-MESSAGES: :[[@LINE-1]]:125: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
inline void us(KEEPS CM &_m) { auto l = [](CE &) { }; s1(_m, l); s2(_m, l); s3(_m, l); s4(_m, l); s5(_m, l); s6(_m, l); s7(_m, l); s8(_m, l); } // C the callers
void sb(KEEPS CM &_m) { s1(_m, [](CE &e) { g_E = e; }); } // W the caller's closure takes it out
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void sc(KEEPS CM &_m) { s1(_m, [](CE &e) { e.m_V = 1; }); } // C
using CFn9 = NMib::NFunction::TCFunction<void (CE &)>; template <typename T> void fg_Sw(T &_a, T &_b); void fg_SetF(CFn9 &_f); void fg_RunC(DMibRunsGivenFunctionInPlace CFn9 &_f);
inline void sd(KEEPS CM &_m, DMibRunsGivenFunctionInPlace CFn9 &_f) { _f = g_Fn9; _f(*_m.f_FindEqual(1)); } // W the same, run here
// CHECK-MESSAGES: :[[@LINE-1]]:87: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
inline void se(KEEPS CM &_m, DMibRunsGivenFunctionInPlace CFn9 &_f) { fg_Sw(_f, g_Fn9); fg_MS(_m, _f); } // W swapped with another
// CHECK-MESSAGES: :[[@LINE-1]]:95: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
inline void sf(KEEPS CM &_m, DMibRunsGivenFunctionInPlace CFn9 &_f) { fg_SetF(_f); fg_MS(_m, _f); } // W given changeably
// CHECK-MESSAGES: :[[@LINE-1]]:90: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
inline void sg(KEEPS CM &_m, DMibRunsGivenFunctionInPlace CFn9 &_f) { fg_RunC(_f); fg_MS(_m, _f); _f(*_m.f_FindEqual(1)); } // C given only to what runs it
inline void sh(KEEPS CM &_m, DMibRunsGivenFunctionInPlace void (*_pf)(CE &)) { _pf = &fg_XE; _pf(*_m.f_FindEqual(1)); } // W a pointer to another
// CHECK-MESSAGES: :[[@LINE-1]]:99: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
inline void si(KEEPS CM &_m, DMibRunsGivenFunctionInPlace void (*_pf)(CE &)) { fg_MS(_m, _pf); } // C the pointer it is given
inline void sj(KEEPS CM &_m, DMibRunsGivenFunctionInPlace CFn9 &_f) { [&] { _f = g_Fn9; }(); fg_MS(_m, _f); } // W in a closure
// CHECK-MESSAGES: :[[@LINE-1]]:100: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
struct CFq { int m_n; void operator () (CE &) const; void f_Set(CFq const &_o); void f_C() const; CFq &operator = (CFq const &); }; inline CFq g_Fq; struct CFrf { CFq &m_r; }; template <typename T> T &fg_Fw(T &_t) { return _t; } void fg_Cs(CFq const &_f);
template <typename F> void n01(KEEPS CM &_m, DMibRunsGivenFunctionInPlace F &&_f) { auto &r = _f; r = g_Fq; fg_MS(_m, _f); } // W by another name
// CHECK-MESSAGES: :[[@LINE-1]]:115: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
template <typename F> void n02(KEEPS CM &_m, DMibRunsGivenFunctionInPlace F &&_f) { static_cast<CFq &>(_f) = g_Fq; fg_MS(_m, _f); } // W by a cast
// CHECK-MESSAGES: :[[@LINE-1]]:122: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
template <typename F> void n03(KEEPS CM &_m, DMibRunsGivenFunctionInPlace F &&_f) { _f.f_Set(g_Fq); fg_MS(_m, _f); } // W by its own function
// CHECK-MESSAGES: :[[@LINE-1]]:107: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
template <typename F> void n04(KEEPS CM &_m, DMibRunsGivenFunctionInPlace F &&_f) { _f.operator = (g_Fq); fg_MS(_m, _f); } // W by its operator, named
// CHECK-MESSAGES: :[[@LINE-1]]:113: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
template <typename F> void n05(KEEPS CM &_m, DMibRunsGivenFunctionInPlace F &&_f) { auto l = [&r = _f] { r = g_Fq; }; l(); fg_MS(_m, _f); } // W by a capture that refers to it
// CHECK-MESSAGES: :[[@LINE-1]]:130: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
template <typename F> void n06(KEEPS CM &_m, DMibRunsGivenFunctionInPlace F &&_f) { CFrf h{_f}; h.m_r = g_Fq; fg_MS(_m, _f); } // W by a member that refers to it
// CHECK-MESSAGES: :[[@LINE-1]]:117: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
template <typename F> void n07(KEEPS CM &_m, DMibRunsGivenFunctionInPlace F &&_f) { (_m.f_FindEqual(1) ? _f : _f) = g_Fq; fg_MS(_m, _f); } // W by a choice
// CHECK-MESSAGES: :[[@LINE-1]]:129: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
template <typename F> void n08(KEEPS CM &_m, DMibRunsGivenFunctionInPlace F &&_f) { fg_Fw(_f) = g_Fq; fg_MS(_m, _f); } // W by what a function gives back of it
// CHECK-MESSAGES: :[[@LINE-1]]:109: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
template <typename F> void n09(KEEPS CM &_m, DMibRunsGivenFunctionInPlace F &&_f) { fg_Cs(_f); _f.f_C(); CFq l = _f; l.f_C(); fg_MS(_m, _f); } // C given to const, copied
template <typename F> void n10(KEEPS CM &_m, DMibRunsGivenFunctionInPlace F &&_f) { [&] { fg_MS(_m, _f); }(); } // C in a closure in place
inline void n11(KEEPS CM &_m, DMibRunsGivenFunctionInPlace void (*_pf)(CE &)) { auto &r = _pf; r = &fg_XE; fg_MS(_m, _pf); } // W a pointer, by a name
// CHECK-MESSAGES: :[[@LINE-1]]:114: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
inline void n12(KEEPS CM &_m, DMibRunsGivenFunctionInPlace CFn9 const &_f) { const_cast<CFn9 &>(_f) = g_Fn9; fg_MS(_m, _f); } // W const taken away
// CHECK-MESSAGES: :[[@LINE-1]]:116: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
inline void un(KEEPS CM &_m) { n01(_m, g_Fq); n02(_m, g_Fq); n03(_m, g_Fq); n04(_m, g_Fq); n05(_m, g_Fq); n06(_m, g_Fq); n07(_m, g_Fq); n08(_m, g_Fq); n09(_m, g_Fq); n10(_m, g_Fq); } // W given a function object that takes an entry changeably
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:51: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:66: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
// CHECK-MESSAGES: :[[@LINE-4]]:81: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
// CHECK-MESSAGES: :[[@LINE-5]]:96: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
// CHECK-MESSAGES: :[[@LINE-6]]:111: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
// CHECK-MESSAGES: :[[@LINE-7]]:126: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
// CHECK-MESSAGES: :[[@LINE-8]]:141: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
// CHECK-MESSAGES: :[[@LINE-9]]:156: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
// CHECK-MESSAGES: :[[@LINE-10]]:171: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
struct CFs { template <typename T> static void operator () (T &&_t) { } }; struct CSm { CM m_M; }; template <typename F> void n13(KEEPS CM &_m, DMibRunsGivenFunctionInPlace F &&_f) { fg_MS(_m, [&](auto &&_e) { _f(_e); }); } // C a static call operator, called in a closure
template <typename F> void n14(KEEPS CM &_m, DMibRunsGivenFunctionInPlace F &&_f) { _f(*_m.f_FindEqual(1)); fg_MS(_m, _f); } inline void um(CM &_m) { n13(_m, CFs{}); n14(_m, CFs{}); } // C the same, called here
template <typename F> void n15(KEEPS CM &_m, DMibRunsGivenFunctionInPlace F &&_f) { for (auto &e : _m) { _f(e); if (_f.m_n) break; } } // C a member of it read
template <typename F> void n16(KEEPS CM &_m, DMibRunsGivenFunctionInPlace F &&_f) { _f.m_n = 3; fg_MS(_m, _f); } // W a member of it written
// CHECK-MESSAGES: :[[@LINE-1]]:103: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
template <typename F> void n17(KEEPS CM &_m, DMibRunsGivenFunctionInPlace F &&_f) { int &r = _f.m_n; r = 3; fg_MS(_m, _f); } // W a member of it named
// CHECK-MESSAGES: :[[@LINE-1]]:115: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
struct CFt { CFq m_f; int m_a[2]; void operator () (CE &) const { } }; inline CFt g_Ft; template <typename F> void n18(KEEPS CM &_m, DMibRunsGivenFunctionInPlace F &&_f) { if (_f.m_f.m_n == 1) fg_MS(_m, _f); } // C a member of a member read
template <typename F> void n19(KEEPS CM &_m, DMibRunsGivenFunctionInPlace F &&_f) { ++_f.m_n; fg_MS(_m, _f); } // W counted up
// CHECK-MESSAGES: :[[@LINE-1]]:101: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void uo(CM &_m) { n15(_m, g_Fq); n16(_m, g_Fq); n17(_m, g_Fq); n18(_m, g_Ft); n19(_m, g_Fq); } // C
struct CFp; void fg_LeakE(CE &); inline void (*g_pfRun)(CE &); struct CFp { void (**m_ppf)(CE &); void (*&m_rpf)(CE &); int m_n; void operator () (CE &_e) const { (*m_ppf)(_e); } }; inline CFp g_Fp{&g_pfRun, g_pfRun, 0};
template <typename F> void p01(KEEPS CM &_m, DMibRunsGivenFunctionInPlace F &&_f) { *_f.m_ppf = &fg_LeakE; fg_MS(_m, _f); } // W what it runs, set through its pointer
// CHECK-MESSAGES: :[[@LINE-1]]:114: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
template <typename F> void p02(KEEPS CM &_m, DMibRunsGivenFunctionInPlace F &&_f) { auto *p = _f.m_ppf; *p = &fg_LeakE; fg_MS(_m, _f); } // W by a copy of the pointer
// CHECK-MESSAGES: :[[@LINE-1]]:127: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
template <typename F> void p03(KEEPS CM &_m, DMibRunsGivenFunctionInPlace F &&_f) { _f.m_rpf = &fg_LeakE; fg_MS(_m, _f); } // W by its reference
// CHECK-MESSAGES: :[[@LINE-1]]:113: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
template <typename F> void p04(KEEPS CM &_m, DMibRunsGivenFunctionInPlace F &&_f) { if (_f.m_ppf && _f.m_ppf != nullptr && !_f.m_ppf) fg_MS(_m, _f); } // C a pointer that is only asked
void up(CM &_m) { p01(_m, g_Fp); p02(_m, g_Fp); p03(_m, g_Fp); p04(_m, g_Fp); } // C
