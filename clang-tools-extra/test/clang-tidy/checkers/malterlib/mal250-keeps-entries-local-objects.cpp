// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -fblocks -I %S/Inputs

// DMibKeepsEntries on a parameter: an object, a closure or storage of its own that is given an entry. W: reported; C: clean.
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

void g01(KEEPS CM &_m) { COwn o; o.m_pE = _m.f_FindEqual(1); g_pE = o.m_pE; } // W an object's member, out
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void g02(KEEPS CM &_m) { COwn o; o.m_pE = _m.f_FindEqual(1); g_O = o; } // W the object, out
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void g03(KEEPS CM &_m) { COwn o; o.m_pE = _m.f_FindEqual(1); COwn p = o; g_pE = p.m_pE; } // W by a copy of it
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void g04(KEEPS CM &_m) { COwn o; o.m_pE = _m.f_FindEqual(1); fg_OX(o); } // W given changeably
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void g05(KEEPS CM &_m) { COwn o; o.m_pE = _m.f_FindEqual(1); fg_OV(o); } // W ? by value
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void g06(KEEPS CM &_m) { COwn o; o.m_pE = _m.f_FindEqual(1); g_w = *(unsigned long *)&o.m_pE; } // W read as a number
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void g07(KEEPS CM &_m) { COwn o; o.m_pE = _m.f_FindEqual(1); __builtin_memcpy(&g_O, &o, sizeof(o)); } // W bytes
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void g08(KEEPS CM &_m) { COwn o; auto &r = o; o.m_pE = _m.f_FindEqual(1); g_pE = r.m_pE; } // W by another name of it
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void g09(KEEPS CM &_m) { COwn o; COwn *q = &o; o.m_pE = _m.f_FindEqual(1); g_pE = q->m_pE; } // W by a pointer to it
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void g10(KEEPS CM &_m) { COwn o; auto l = [&] { g_pE = o.m_pE; }; o.m_pE = _m.f_FindEqual(1); l(); } // W by a closure made before
// CHECK-MESSAGES: :[[@LINE-1]]:76: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void g11(KEEPS CM &_m) { CNst o; o.m_a = _m.f_FindEqual(1); g_w = o.m_b; } // W an unnamed union in it
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void g12(KEEPS CM &_m) { CUn o; o.m_u.m_a = _m.f_FindEqual(1); g_w = o.m_u.m_b; } // W a named one
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void g13(KEEPS CM &_m) { UU u; u.a = _m.f_FindEqual(1); g_w = u.b; } // W a union
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void g14(KEEPS CM &_m) { COwn o; o.m_pE = _m.f_FindEqual(1); g_n = o.m_pE->m_V; } // C a number through it
void g15(KEEPS CM &_m) { COwn o; o.m_pE = _m.f_FindEqual(1); g_E = *o.m_pE; } // W the entry through it
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void g16(KEEPS CM &_m) { COwn o; o.m_pE = _m.f_FindEqual(1); delete o.m_pE; } // W ended through it
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but an entry of it is ended by this use (names rule N1a) [malterlib-{{.*}}
void g17(KEEPS CM &_m) { COwn o; o.m_pM = &_m; o.m_pM->f_Clear(); } // W the container through one
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it is stored here into 'm_pM', which doesn't declare that it kee{{.*}}
void g18(KEEPS CM &_m) { CNst o; o.m_o.m_pE = _m.f_FindEqual(1); g_pE = o.m_o.m_pE; } // W two deep
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void g19(KEEPS CM &_m) { COwn a[2]; a[0].m_pE = _m.f_FindEqual(1); g_pE = a[0].m_pE; } // W in an array
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void g20(KEEPS CM &_m) { static COwn o; o.m_pE = _m.f_FindEqual(1); } // W a static one
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void i01(KEEPS CM &_m) { g_E = fg_InR([&] { return *_m.f_FindEqual(1); }); } // W its result, by what runs it
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void i02(KEEPS CM &_m) { fg_InV([&] { return *_m.f_FindEqual(1); }); } // W ? run by one that gives nothing
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void i03(KEEPS CM &_m) { CE l = fg_InR([&] { return *_m.f_FindEqual(1); }); (void)l; } // W  its result, a local that stays
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void i04(KEEPS CM &_m) { fg_UndR([&] { return *_m.f_FindEqual(1); }); } // W run by an undeclared one
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:48: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void i05(KEEPS CM &_m) { auto l = [&]() -> CE & { return *_m.f_FindEqual(1); }; g_pE = &l(); } // W a reference by a closure
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:59: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void i06(KEEPS CM &_m) { auto l = [&] { return *_m.f_FindEqual(1); }; CE a = l(); (void)a; g_E = l(); } // W called twice, once out
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:49: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void i07(KEEPS CM &_m) { auto l = [&] { return *_m.f_FindEqual(1); }; auto m = l; g_E = m(); } // W by a copy of the closure
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:49: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void i08(KEEPS CM &_m) { auto l = [&] { return [&] { return *_m.f_FindEqual(1); }; }; g_E = l()(); } // W a closure of a closure
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:49: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:62: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void i09(KEEPS CM &_m) { auto l = [&] { return *_m.f_FindEqual(1); }; g_E = std::invoke(l); } // W invoked
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void i10(KEEPS CM &_m) { auto l = [&](auto) { return *_m.f_FindEqual(1); }; g_E = l(1); } // W generic
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:55: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void i11(KEEPS CM &_m) { auto l = [&] { return *_m.f_FindEqual(1); }; g_fn = l; } // W ? kept as a function object
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:49: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void i12(KEEPS CM &_m) { auto l = [&] { return _m.f_FindEqual(1); }; delete l(); } // W ended by its result
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but an entry of it is ended by this use (names rule N1a) [malterlib-{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:48: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but an entry of it is ended by this use (names rule N1a) [malterlib-{{.*}}
void i13(KEEPS CM &_m) { auto l = [&] { return *_m.f_FindEqual(1); }; auto &r = l; g_E = r(); } // W by another name
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:49: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void i14(KEEPS CM &_m) { auto l = [&] { if (fg_B()) return CE(); return *_m.f_FindEqual(1); }; g_E = l(); } // W one of two
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:74: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void i15(KEEPS CM &_m) { auto l = [&] { return _m.f_FindEqual(1)->m_V; }; g_n = l(); } // C a number
void j01(KEEPS CV2 &_v) { auto &r = _v; g_n = r.f_GetLen(); } // C the length by another name
void j02(KEEPS CMV &_m) { g_n = _m.f_FindEqual(1)->f_GetLen(); } // C ? the length of an entry that is a container
void j03(KEEPS CMV &_m) { g_t = _m.f_FindEqual(1)->f_GetLen(); } // C  the same, wide
void j04(KEEPS CMsz &_m) { g_n = (int)(_m.f_FindEqual(1)->m_nWide + 1); } // C computed, narrowed
void j05(KEEPS CM &_m) { g_n = (int)(unsigned long)_m.f_FindEqual(1); } // W ? an address narrowed: a piece
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void j06(KEEPS CMe &_m) { fg_LkB(*_m.f_FindEqual(1)); } // C  an entry given as its base of numbers
void j07(KEEPS CMe &_m) { g_pEd = (CEd *)&fg_IdB(*_m.f_FindEqual(1)); } // W given back as that, and cast
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void j08(KEEPS CM &_m) { fg_LkI(_m.f_FindEqual(1)->m_V); } // C a number by reference
void j09(KEEPS CM &_m) { g_pn = const_cast<int *>(&fg_IdI(_m.f_FindEqual(1)->m_V)); } // W the same, given back
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void l01(KEEPS CM &_m) { void *p = &g_E; new (p) CE(*_m.f_FindEqual(1)); } // W by a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void l02(KEEPS CM &_m) { new (CTag(), &g_E) CE(*_m.f_FindEqual(1)); } // W a tag first
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void l03(KEEPS CM &_m) { CE b; new (&b) CE(*_m.f_FindEqual(1)); g_E = b; } // W into a local, then out
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void l04(KEEPS CM &_m) { CE b; CE *q = new (&b) CE(*_m.f_FindEqual(1)); g_E = *q; } // W by what it gives
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void l05(KEEPS CM &_m) { new (&g_pE) CE *(_m.f_FindEqual(1)); } // W an address placed
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void l06(KEEPS CM &_m) { new (&g_O) COwn{nullptr, _m.f_FindEqual(1)}; } // W an aggregate placed
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void l07(KEEPS CM &_m) { new (&g_n) int(_m.f_FindEqual(1)->m_V); } // C a number placed
void l08(KEEPS CM &_m) { new (&g_E) CE(static_cast<CE &&>(*_m.f_FindEqual(1))); } // W moved
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void l09(KEEPS CM &_m) { CE l = *_m.f_FindEqual(1); new (&g_E) CE(l); } // W by a local
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void l10(KEEPS CM &_m) { new (_m.f_FindEqual(2)) CE(*_m.f_FindEqual(1)); } // W over another entry
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:54: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void l11(KEEPS CM &_m) { alignas(8) char b[16]; new (b) CE(*_m.f_FindEqual(1)); } // C ? into bytes of its own
void m01(KEEPS CM &_m) { auto *p = _m.f_FindEqual(1); delete p; } // W a local pointer
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but an entry of it is ended by this use (names rule N1a) [malterlib-{{.*}}
void m02(KEEPS CM &_m) { for (auto &e : _m) delete &e; } // W each
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but an entry of it is ended by this use (names rule N1a) [malterlib-{{.*}}
void m03(KEEPS CM &_m) { auto l = [&] { delete _m.f_FindEqual(1); }; l(); } // W in a closure
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but an entry of it is ended by this use (names rule N1a) [malterlib-{{.*}}
void m04(KEEPS CMx &_m) { _m.f_FindEqual(1)->~CPlx(); new (_m.f_FindEqual(1)) CPlx(); } // W ended and made again
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but an entry of it is ended by this use (names rule N1a) [malterlib-{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:60: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void m05(KEEPS CMx &_m) { CPlx l = *_m.f_FindEqual(1); l.~CPlx(); } // C  a copy ended
void m06(KEEPS CM &_m) { delete _m.f_FindEqual(1)->m_p; } // C ? what a member points to
void m07(KEEPS CM &_m) { auto i = _m.f_GetIterator(); (*i).~CE(); } // W by an iterator
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but an entry of it is ended by this use (names rule N1a) [malterlib-{{.*}}
void m08(KEEPS CM &_m) { using T = CE; _m.f_FindEqual(1)->T::~T(); } // W qualified
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but an entry of it is ended by this use (names rule N1a) [malterlib-{{.*}}
void m09(KEEPS CM &_m) { fg_B() ? _m.f_FindEqual(1)->~CE() : (void)0; } // W on one way
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but an entry of it is ended by this use (names rule N1a) [malterlib-{{.*}}
void n01(KEEPS CM2 &_m) { _m.f_FindEqual(1)->f_At(g_E); } // W  a declared accessor that is given something to fill
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void n02(KEEPS CM2 &_m) { g_E = _m.f_FindEqual(1)->f_Self(); } // W what it gives
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void n03(KEEPS CM2 &_m) { g_n = _m.f_FindEqual(1)->f_Self().m_V; } // C a number of that
void n04(KEEPS CM2 &_m) { _m.f_FindEqual(1)->f_Kx(g_E); } // W  declared DMibKeepsEntries on an entry
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
template <typename F> void q01(KEEPS CM &_m, DMibRunsGivenFunctionInPlace F &&_f) { auto &r = _f(*_m.f_FindEqual(1)); g_pE = &r; } inline void uq1() { q01(g_M, [](CE &e) -> CE & { return e; }); } // W its result by a name
// CHECK-MESSAGES: :[[@LINE-1]]:99: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
template <typename F> void q02(KEEPS CM &_m, DMibRunsGivenFunctionInPlace F &&_f) { g_n = _f(*_m.f_FindEqual(1)); } inline void uq2() { q02(g_M, [](CE &e) { return e.m_V; }); } // C a number
template <typename F> void q03(KEEPS CM &_m, DMibRunsGivenFunctionInPlace F &&_f) { _f(_f(*_m.f_FindEqual(1))); } inline void uq3() { q03(g_M, [](CE &e) -> CE & { return e; }); } // C back into it
template <typename F> void q04(KEEPS CM &_m, DMibRunsGivenFunctionInPlace F &&_f) { delete &_f(*_m.f_FindEqual(1)); } inline void uq4() { q04(g_M, [](CE &e) -> CE & { return e; }); } // W ended by it
// CHECK-MESSAGES: :[[@LINE-1]]:97: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but an entry of it is ended by this use (names rule N1a) [malterlib-{{.*}}
template <typename F> TCUnsafeFuture<int> q05(KEEPS CM &_m, DMibRunsGivenFunctionBeforeCompletion F &&_f) { g_E = co_await _f(*_m.f_FindEqual(1)); co_return 0; } inline TCUnsafeFuture<int> uq5() { co_await q05(g_M, [](CE &e) -> TCUnsafeFuture<CE> { co_return e; }); co_return 0; } // W what its future gives
// CHECK-MESSAGES: :[[@LINE-1]]:128: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
template <typename F> TCUnsafeFuture<int> q06(KEEPS CM &_m, DMibRunsGivenFunctionBeforeCompletion F &&_f) { co_await _f(*_m.f_FindEqual(1)); co_return 0; } inline TCUnsafeFuture<int> uq6() { co_await q06(g_M, [](CE &e) -> TCUnsafeFuture<int> { co_return 0; }); co_return 0; } // C awaited
inline auto q07 = [](KEEPS CM &_m) { return *_m.f_FindEqual(1); }; // C a closure's own result
inline auto q08 = [](KEEPS auto &_m) { return *_m.f_FindEqual(1); }; inline void uq8() { q08(g_M); } // C a generic closure's
inline auto q09 = [](KEEPS auto &_m) { g_E = *_m.f_FindEqual(1); }; inline void uq9() { q09(g_M); } // W and out of it
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
inline auto q10 = [](KEEPS CM &_m) { auto l = [&] { return *_m.f_FindEqual(1); }; g_E = l(); }; // W a closure in a closure
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:61: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
TCUnsafeFuture<int> q11(KEEPS CM &_m) { co_return (g_E = *_m.f_FindEqual(1), 0); } // W on the way to its result
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
TCUnsafeFuture<int> q12(KEEPS CM &_m) { auto l = [&]() -> TCUnsafeFuture<CE> { co_return *_m.f_FindEqual(1); }; g_E = co_await l(); co_return 0; } // W the co_return of a closure in it
// CHECK-MESSAGES: :[[@LINE-1]]:91: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
COwn q13(KEEPS CM &_m) { COwn o; o.m_pE = _m.f_FindEqual(1); g_O = o; return o; } // W kept and given back
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
struct CVa { virtual void f(int, KEEPS CM &_m); }; struct CVb : CVa { }; struct CVc : CVb { void f(int, CM &_m) override { _m.f_Clear(); } }; // W two levels
// CHECK-MESSAGES: :[[@LINE-1]]:124: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Clear' here (names rule N1a) [ma{{.*}}
struct CVd { virtual void f(KEEPS CM &_m) = 0; }; struct CVe { virtual void f(CM &_m) = 0; }; struct CVf : CVe, CVd { void f(CM &_m) override { _m.f_Clear(); } }; // W the second base has it
// CHECK-MESSAGES: :[[@LINE-1]]:145: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Clear' here (names rule N1a) [ma{{.*}}
void w01(KEEPS int &_n) { } // W the word on a number
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: '_n' is declared to keep the entries of the container it is given (DMibKeepsEntries), but 'int &' is no reference or pointer to a container,{{.*}}
void w02(KEEPS CM _m) { } // W by value
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: '_m' is declared to keep the entries of the container it is given (DMibKeepsEntries), but 'CM' (aka 'TCMap<int, CE>') is no reference or poi{{.*}}
void w03(KEEPS CHas &_h) { } // W a class that has one
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: '_h' is declared to keep the entries of the container it is given (DMibKeepsEntries), but 'CHas &' is no reference or pointer to a container{{.*}}
void w04(KEEPS CM *&_p) { } // W a reference to a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: '_p' is declared to keep the entries of the container it is given (DMibKeepsEntries), but 'CM *&' (aka 'TCMap<int, CE> *&') is no reference {{.*}}
template <typename C> void w05(KEEPS C &_c) { _c.f_Any(); } struct CAny { void f_Any(); }; inline CAny g_Any; inline void uw5() { w05(g_Any); } // C a template made with what is no container
template <typename C> void w06(KEEPS TNc<C> &_c) { } // C a template on a class that never is one
struct CPriv : private CM { friend void w07(KEEPS CPriv &_m) { static_cast<CM &>(_m).f_Clear(); } }; // W a private base
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Clear' here (names rule N1a) [ma{{.*}}
