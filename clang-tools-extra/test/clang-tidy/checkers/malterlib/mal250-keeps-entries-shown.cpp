// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', KeptConstParameters: true}}" -- -fblocks -I %S/Inputs

// DMibKeepsEntries on a parameter: what is shown not to be an entry, and what is given back by a function to const. W: reported; C: clean.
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

enum CNu : unsigned long { };  struct CArn { alignas(8) char m_b[64]; }; inline CArn g_Arn; inline void *operator new(__SIZE_TYPE__, CArn &_a) noexcept { return _a.m_b; } struct CArP { char *m_p; }; inline CArP g_ArP; inline void *operator new(__SIZE_TYPE__, CArP &_a) noexcept { return _a.m_p; } inline void *operator new(__SIZE_TYPE__, void *_p, int) noexcept { return _p; } inline void *operator new(__SIZE_TYPE__, CNu _n) noexcept { return (void *)_n; } struct CNq { int m_z; CNq const &f_Max(CNq const &_o) const; CNq &f_Min(CNq &_o); CNq const &operator | (CNq const &_o) const; }; using CMq = TCMap<int, CNq>; struct CNr : CNq { int *m_p; }; using CMr = TCMap<int, CNr>; inline CNq g_Q; inline CNq const *g_pQ; CNq const &fg_MaxQ(CNq const &_a, CNq const &_b); template <typename T> struct TOpt { alignas(T) char m_b[sizeof(T)]; T &operator * (); T *operator -> (); }; struct COut { COut &operator << (int const &_n); COut &operator << (CNq const &_q); }; inline COut g_Out; inline COut *g_pOut; int const &fg_MaxI(int const &_a, int const &_b); inline int const *g_pcI; struct CItH { CIt m_i; }; inline char g_buf[64];
void a01(KEEPS CM &_m) { auto i = _m.f_GetIterator(); CE *p = &*i; CE *&r = p; delete r; } // W by a reference to the pointer
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but an entry of it is ended by this use (names rule N1a) [malterlib-{{.*}}
void a02(KEEPS CM &_m) { auto i = _m.f_GetIterator(); CE *a[2]; a[0] = &*i; delete a[0]; } // W by a local array
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but an entry of it is ended by this use (names rule N1a) [malterlib-{{.*}}
void a03(KEEPS CM &_m) { auto i = _m.f_GetIterator(); CE *a[1] = {&*i}; delete a[0]; } // W by its initializer
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but an entry of it is ended by this use (names rule N1a) [malterlib-{{.*}}
void a04(KEEPS CM &_m) { auto i = _m.f_GetIterator(); CE *p = &*i; CE **pp = &p; delete *pp; } // W by a pointer to it
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but an entry of it is ended by this use (names rule N1a) [malterlib-{{.*}}
void a05(KEEPS CM &_m) { auto i = _m.f_GetIterator(); auto l = [&] { return &*i; }; delete l(); } // W by a closure's result
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but an entry of it is ended by this use (names rule N1a) [malterlib-{{.*}}
void a06(KEEPS CM &_m) { auto i = _m.f_GetIterator(); auto l = [&]() -> CE & { return *i; }; l().~CE(); } // W by a closure's reference
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but an entry of it is ended by this use (names rule N1a) [malterlib-{{.*}}
void a07(KEEPS CM &_m) { auto i = _m.f_GetIterator(); COwn o; o.m_pE = &*i; delete o.m_pE; } // W by a member of a local
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but an entry of it is ended by this use (names rule N1a) [malterlib-{{.*}}
void a08(KEEPS CM &_m) { auto i = _m.f_GetIterator(); COwn o; o.m_pE = &*i; COwn *q = &o; delete q->m_pE; } // W the same by a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but an entry of it is ended by this use (names rule N1a) [malterlib-{{.*}}
void a09(KEEPS CM &_m) { auto i = _m.f_GetIterator(); COwn o; o.m_pE = &*i; COwn &q = o; delete q.m_pE; } // W the same by a reference
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but an entry of it is ended by this use (names rule N1a) [malterlib-{{.*}}
void a10(KEEPS CM &_m) { CItH h{_m.f_GetIterator()}; (*h.m_i).~CE(); } // W an iterator in a local
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but an entry of it is ended by this use (names rule N1a) [malterlib-{{.*}}
void a11(KEEPS CM &_m) { CIt *q; auto i = _m.f_GetIterator(); q = &i; (**q).~CE(); } // W a pointer to the iterator
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but an entry of it is ended by this use (names rule N1a) [malterlib-{{.*}}
void a12(KEEPS CM &_m) { auto i = _m.f_GetIterator(); CE *p = nullptr; p = &*i; delete p; } // W assigned later
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but an entry of it is ended by this use (names rule N1a) [malterlib-{{.*}}
void a13(KEEPS CM &_m) { auto i = _m.f_GetIterator(); CE *p = &*i, *q = p; delete q; } // W two pointers
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but an entry of it is ended by this use (names rule N1a) [malterlib-{{.*}}
void a14(KEEPS CM &_m) { auto i = _m.f_GetIterator(); delete (CE *)(void *)&*i; } // W cast
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but an entry of it is ended by this use (names rule N1a) [malterlib-{{.*}}
void a15(KEEPS CM &_m) { auto i = _m.f_GetIterator(); if (fg_B()) delete &*i; } // W on one way
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but an entry of it is ended by this use (names rule N1a) [malterlib-{{.*}}
void a16(KEEPS CM &_m) { for (auto i = _m.f_GetIterator(); i; ++i) { auto l = [&] { i->~CE(); }; l(); } } // W in a closure
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but an entry of it is ended by this use (names rule N1a) [malterlib-{{.*}}
void a17(KEEPS CMpp &_m) { for (auto &p : _m) { CE *q = p; delete q; } } // C what an entry points to
void a18(KEEPS CMpp &_m) { for (auto &p : _m) p->~CE(); } // C the same, its destructor
void a19(KEEPS CM &_m) { auto i = _m.f_GetIterator(); int *p = i->m_p; delete p; } // C what a member points to
void a20(KEEPS TCMap<int, TOpt<CE>> &_m) { auto i = _m.f_GetIterator(); (**i).~CE(); } // W the value inside an entry, by its own operator
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but an entry of it is ended by this use (names rule N1a) [malterlib-{{.*}}
void a21(KEEPS TCMap<int, TCVector<CE>> &_m) { auto i = _m.f_GetIterator(); (*i)[0].~CE(); } // W an entry of an entry
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but an entry of it is ended by this use (names rule N1a) [malterlib-{{.*}}
void a22(KEEPS CM &_m) { auto i = _m.f_GetIterator(); CE l = *i; l.~CE(); } // C ? a copy
void a23(KEEPS CMpp &_m) { auto i = _m.f_GetIterator(); CE **pp = &*i; delete *pp; } // C what it points to, by its address
void a24(KEEPS CM &_m) { CE *p; { auto i = _m.f_GetIterator(); p = new CE(*i); } delete p; } // C a copy of its own on the heap
void b01(KEEPS CM &_m) { new (g_Arn) CE(*_m.f_FindEqual(1)); } // W into a global arena, given by reference
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void b02(KEEPS CM &_m) { new (g_ArP) CE(*_m.f_FindEqual(1)); } // W the same, that has a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void b03(KEEPS CM &_m) { new (&g_E, 1) CE(*_m.f_FindEqual(1)); } // W a number second
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void b04(KEEPS CM &_m) { new ((CNu)(unsigned long)&g_E) CE(*_m.f_FindEqual(1)); } // C missed: an address given as a number to a placement new
void b05(KEEPS CM &_m) { new ((void *)g_buf) CE(*_m.f_FindEqual(1)); } // W a global array
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void b06(KEEPS CM &_m) { CArn a; new (a) CE(*_m.f_FindEqual(1)); } // W false: an arena of its own is not told from another
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void b07(KEEPS CM &_m) { alignas(8) char b[16]; CE *p = new (b) CE(*_m.f_FindEqual(1)); g_E = *p; } // W a local array, then out
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void b08(KEEPS CM &_m) { alignas(8) char b[16]; new (b) CE(*_m.f_FindEqual(1)); g_E = *(CE *)b; } // W the same, by the array
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void b09(KEEPS CM &_m) { static char b[16]; new (b) CE(*_m.f_FindEqual(1)); } // W a static array
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void b10(KEEPS CM &_m) { alignas(8) char b[16]; char *q = b; new (q) CE(*_m.f_FindEqual(1)); } // W false: storage of its own by a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void b11(KEEPS CM &_m) { alignas(8) char b[16]; new (b) CE(*_m.f_FindEqual(1)); __builtin_memcpy(&g_E, b, 16); } // W its bytes out
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c01(KEEPS CMq &_m) { g_pQ = &g_Q.f_Max(*_m.f_FindEqual(1)); } // W a member function that gives its ARGUMENT back, of the object's type
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c02(KEEPS CMr &_m) { g_pQ = &g_Q.f_Max(*_m.f_FindEqual(1)); } // W the base of an entry
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c03(KEEPS CMq &_m) { g_pQ = &(g_Q | *_m.f_FindEqual(1)); } // W by an operator
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c04(KEEPS CMq &_m) { g_pQ = &fg_MaxQ(g_Q, *_m.f_FindEqual(1)); } // W the free twin
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c05(KEEPS CMq &_m) { g_pOut = &(g_Out << *_m.f_FindEqual(1)); } // C the object given back
void c06(KEEPS CM &_m) { g_pOut = &(g_Out << _m.f_FindEqual(1)->m_V << 2); } // C the same, a number
void c07(KEEPS CM &_m) { g_pcI = &fg_MaxI(g_n, _m.f_FindEqual(1)->m_V); } // W the free twin of a number
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c08(KEEPS CMq &_m) { g_pQ = &_m.f_FindEqual(1)->f_Max(g_Q); } // W called on the entry
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c09(KEEPS CMq &_m) { g_pQ = &g_Q.f_Min(*_m.f_FindEqual(1)); } // W changeably
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c10(KEEPS CMq &_m) { CNq const &r = g_Q.f_Max(*_m.f_FindEqual(1)); g_pQ = &r; } // W by a name
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c11(KEEPS CMq &_m) { g_n = g_Q.f_Max(*_m.f_FindEqual(1)).m_z; } // C a number of it
