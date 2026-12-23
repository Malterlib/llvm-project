// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', KeptConstParameters: true}}" -- -fblocks -I %S/Inputs

// DMibKeepsEntries on a parameter: an entry ended through an iterator, storage named by more than one argument, a number given back. W: reported; C: clean.
#include "malterlib-runs-to-completion.h"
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


struct CTg { }; struct CPool { void *m_p; }; void *operator new(__SIZE_TYPE__, CTg, void *_p) noexcept; void *operator new(__SIZE_TYPE__, CPool &) noexcept; void *operator new(__SIZE_TYPE__, void *_p, void *_q) noexcept; int const &fg_Same(int const &_n); int fg_Twice(int const &_n); struct COut { COut &operator << (int const &_n); int const *m_p; }; inline int const *g_pcn; inline COut g_o; void fg_SetP(CE **_pp);
void a01(KEEPS CM &_m) { auto i = _m.f_GetIterator(); CE *p = nullptr; p = &*i; delete p; } // W assigned later
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but an entry of it is ended by this use (names rule N1a) [malterlib-{{.*}}
void a02(KEEPS CM &_m) { auto i = _m.f_GetIterator(); CE *p = nullptr; auto l = [&] { p = &*i; }; l(); delete p; } // W in a closure
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but an entry of it is ended by this use (names rule N1a) [malterlib-{{.*}}
void a03(KEEPS CM &_m) { auto i = _m.f_GetIterator(); CE *p = &*i; CE *q = p; delete q; } // W by another pointer
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but an entry of it is ended by this use (names rule N1a) [malterlib-{{.*}}
void a04(KEEPS CM &_m) { auto i = _m.f_GetIterator(); CE *p = fg_B() ? &*i : nullptr; delete p; } // W chosen
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but an entry of it is ended by this use (names rule N1a) [malterlib-{{.*}}
void a05(KEEPS CM &_m) { for (auto &e : _m) { int *p = e.m_p; delete p; } } // C what an entry points to, by a local
void a06(KEEPS CM &_m) { for (auto &e : _m) { delete e.m_p; e.m_p = nullptr; } } // C
void a07(KEEPS CMpp &_m) { for (auto *p : _m) delete p; } // C by value
void a08(KEEPS CMpp &_m) { for (auto &p : _m) { auto *q = p; delete q; } } // C
void a09(KEEPS CMpp &_m) { for (auto &p : _m) p->~CE(); } // C the object that an entry points to
void a10(KEEPS CM &_m) { for (auto e : _m) e.~CE(); } // C a copy
void a11(KEEPS CM &_m) { for (auto &e : _m) std::destroy_at(&e); } // W by the function
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void a12(KEEPS CM &_m) { for (auto &e : _m) { auto &f = e; f.~CE(); } } // W a name of a name
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but an entry of it is ended by this use (names rule N1a) [malterlib-{{.*}}
void a13(KEEPS CM &_m) { for (auto &e : _m) new (CTg(), &e) CE(); } // W made again, a tag first
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void b01(KEEPS CM &_m) { CE l[1]; new (CTg(), &l[0]) CE(*_m.f_FindEqual(1)); } // C a tag, and a local
void b02(KEEPS CM &_m, CPool &_p) { new (_p) CE(*_m.f_FindEqual(1)); } // W where a pool says
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void b03(KEEPS CM &_m) { CE l; new (&l, &g_E) CE(*_m.f_FindEqual(1)); } // W one of two isn't its own
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void b04(KEEPS CM &_m) { alignas(CE) char b[sizeof(CE)]; auto *p = new (b) CE(*_m.f_FindEqual(1)); p->~CE(); } // C bytes of its own
void b05(KEEPS CM &_m) { alignas(CE) char b[sizeof(CE)]; auto *p = new (b) CE(*_m.f_FindEqual(1)); g_pE = p; } // W out of them
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:107: warning: 'b' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stor{{.*}}
void b06(KEEPS CM &_m) { alignas(CE) static char s_b[sizeof(CE)]; new (s_b) CE(*_m.f_FindEqual(1)); } // W static ones
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c01(KEEPS CM &_m) { g_pcn = &fg_Same(_m.f_FindEqual(1)->m_V); } // W a number's address given back
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c02(KEEPS CM &_m) { g_n = fg_Same(_m.f_FindEqual(1)->m_V); } // C its value
void c03(KEEPS CM &_m) { g_n = fg_Twice(_m.f_FindEqual(1)->m_V); } // C a number made of it
void c04(KEEPS CM &_m) { g_o << _m.f_FindEqual(1)->m_V; } // C written out: what it gives is the object it is called on
void c05(KEEPS CM &_m) { auto &r = fg_Same(_m.f_FindEqual(1)->m_V); g_pcn = &r; } // W by a name
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
