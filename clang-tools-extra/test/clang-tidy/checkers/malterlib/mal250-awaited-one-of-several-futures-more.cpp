// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs
// Which argument beside a future can hold another one (R177, R195).
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
#include "malterlib-not-given-back.h"
#define DMibCastsAwayConst [[clang::annotate("malterlib-casts-away-const")]]
using NMib::fg_Move;
using NMib::fg_Unannotated;
using TV = char const *;
using FI = TCFuture<int>;
bool fg_B();
FI fg_Wait();
void fg_Nop();
struct CE { int m_V = 0; };
using CMap = TCMap<int, CE>;
using CKeyed = TCMap<CStr, CE>;
struct CState { DMibActorEntries(Destroy) CMap m_Items; };
struct CPl { int m_a = 0; int m_b[2] = {}; CPl *m_pOther = nullptr; };
struct CHint { CE *m_pEntry = nullptr; int m_i = 0; };
struct CRun { int *m_p; int operator () (int) const; explicit operator bool () const; };
struct CRunF { int *m_p; FI operator () () const; };
// What runs the closure. (The functions with no body here ask that it can be called: the call operator of a generic closure
// is instantiated by that; one that nothing instantiates has no code to judge.)
template <typename F> decltype(auto) fg_InPlace(DMibRunsGivenFunctionInPlace F &&_f) { return _f(); }
template <typename F> decltype(auto) fg_InPlaceConst(DMibRunsGivenFunctionInPlace F const &_f) { return _f(); }
template <typename F> decltype(auto) fg_InPlaceValue(DMibRunsGivenFunctionInPlace F _f) { return _f(); }
template <typename F> decltype(auto) fg_InPlacePointer(DMibRunsGivenFunctionInPlace F *_f) { return (*_f)(); }
template <typename F> decltype(auto) fg_ToCompletion(DMibRunsGivenFunctionToCompletion F &&_f) { return _f(); }
struct CErased
{
	template <typename F> requires requires (F &_g) { _g(); } CErased(DMibKeepsArgument F &&_f);
	void operator () () const;
};
void fg_InPlaceErased(DMibRunsGivenFunctionInPlace CErased const &_f);
struct CWaited { CWaited(); CWaited(CWaited &&); DMibWaitsForCompletion int f_Wait(); };
template <typename F> requires requires (F &_g) { _g(); } CWaited fg_Before(DMibRunsGivenFunctionBeforeCompletion F &&_f);
CWaited fg_OtherWaited();
template <typename F> requires requires (F &_g) { _g(); } FI fg_BeforeFuture(DMibRunsGivenFunctionBeforeCompletion F &&_f);
template <typename F> requires requires (F &_g) { _g(); } F const &fg_GivesBack(DMibReturnsPart() F const &_f);
FI &&fg_WrapFuture(DMibReturnsPart() FI &&_Future);
struct CLocalKeeper
{
	template <typename F> requires requires (F &_g) { _g(); } CLocalKeeper(DMibKeepsArgument F &&_f);
	~CLocalKeeper();
	void f_Run();
};
// What keeps it.
inline CErased g_fKept = [] {};
inline void const *g_pvKept;
template <typename F> requires requires (F &_g) { _g(); } void fg_KeepsClosure(DMibKeepsArgument F &&_f);
template <typename F> requires requires (F &_g) { _g(); } void fg_Unknown(F &&_f);
// The consumers of the base statements.
inline CMap *g_pMap;
inline CE g_E;
inline CE *g_pE;
inline int g_i;
inline int *g_pi;
inline int const *g_pci;
inline CPl g_Pl;
void fg_TakeMap(CMap &_m);
void fg_TakeMapPointer(CMap *_p);
void fg_TakeMapConst(CMap const &_m);
void fg_EndsState(DMibEndsArgument CState &_s);
CMap &fg_AnyMap();
inline constexpr char gc_C = 'x';
DMibStaticStorage TV g_p = &gc_C;
TV g_q = &gc_C;
struct CS { DMibStaticStorage TV m_p = &gc_C; TV m_q = &gc_C; };
void fg_Need(DMibStaticStorage TV _p);
struct CNeedObj { void f_Need(DMibStaticStorage TV _p); };
inline CNeedObj g_NeedObj;
struct CNeedCtor { CNeedCtor(DMibStaticStorage TV _p); };
TV fg_Id(TV _p);
DMibStaticStorage TV fg_Static();
struct CKeepPtr { int const *m_p; };
struct CKeepRef { CKeepRef(DMibKeepsArgument int const &_r); };
inline CKeepPtr g_KeepPtr;
void fg_KeepsInt(DMibKeepsArgument int const &_r);
void fg_LendInt(int const &_r);
void fg_LendIntPointer(int const *_p);
inline CRun g_Run{};
inline CRunF g_RunF{};
inline CRun const *g_pRun;
void fg_GiveInPlace(DMibRunsGivenFunctionInPlace CRun const &_f);
void fg_GiveAnywhere(CRun const &_f);
struct CRunHolder { CRun m_f; };
inline CRunHolder g_RunHolder{};
FI fg_KeepsF(DMibKeepsGivenFunction CRunF const &_f);
FI fg_DropsF(CRunF const &_f);
void fg_ChangeInt(int &_i);
int fg_ReadInt(int const &_i);
void fg_WriteInt(int *_p);
DMibReturnsThreadLocal int &fg_ThreadLocal();
// An object that keeps its argument, made by a function that says its result is a part of it.
struct CObj { CObj(); CObj(CObj const &); ~CObj(); int f_Get() const; int m_i; };
template <typename F> struct TCHold { F m_f; TCHold(DMibKeepsArgument F const &_f) : m_f(_f) {} ~TCHold() {} bool operator == (int _i) const; };
template <typename F> TCHold<F> fg_Hold(DMibReturnsPart() F const &_f) { return TCHold<F>(_f); }
// A pointer's value.
struct CCtx;
struct CSess;
CCtx *fg_Ctx();
CSess *fg_New(CCtx *_p);
struct CKeepStr { char const *m_s; void f_Set(DMibKeepsArgument char const *_p) { m_s = _p; } };
// Containers that own their elements, and one of pointers.
struct CElem { CElem *m_pParent; };
struct CElemMap { CElemMap(); CElemMap(CElemMap const &); ~CElemMap(); DMibReturnsPart() CElem &operator [] (int _i); CElem **m_p; };
struct CElemPtrMap { CElemPtrMap(); CElemPtrMap(CElemPtrMap const &); ~CElemPtrMap(); DMibReturnsPart() CElem **f_Find(int _i); CElem **m_p; };
// A string and a view of it.
struct CStrV { CStrV(); CStrV(CStrV const &); ~CStrV(); DMibReturnsPart() char const *f_GetStr() const; char *m_p; };
char const *fg_Second(char const *_n, DMibReturnsPart() CStrV &o_v);
char const *fg_First(DMibReturnsPart() char const *_n, CStrV &o_v);
inline char g_c;


FI &&fg_Either(DMibReturnsPart() FI &&_a, FI &&_b); FI &&fg_EitherBoth(DMibReturnsPart() FI &&_a, DMibReturnsPart() FI &&_b); template <typename... T> FI &&fg_AnyOf(DMibReturnsPart() FI &&_a, T &&..._b); FI &&fg_Timeout(DMibReturnsPart() FI &&_a, int _s); struct CHoldsF { FI m_F; CHoldsF(FI &&_f); }; FI &&fg_EitherH(DMibReturnsPart() FI &&_a, CHoldsF &&_b); FI &&fg_EitherP(DMibReturnsPart() FI &&_a, FI *_pb); FI &&fg_EitherR(DMibReturnsPart() FI &&_a, FI *(&_pb)[2]); FI &&fg_NotDeclared(FI &&_a); FI &&fg_Detached(FI &&_a, int); struct CTag { }; FI &&operator % (DMibReturnsPart() FI &&_a, char const *_p); FI &&operator || (DMibReturnsPart() FI &&_a, FI &&_b); FI &&fg_EitherV(DMibReturnsPart() FI &&_a, ...);
inline CKeepStr g_K; void fg_UseI(int const &);
#define BF fg_BeforeFuture([&] { fg_UseI(_p); })
struct CPlainO { int m_n; char const *m_s; }; struct CDeepF { struct CIn { FI m_F; } m_i; }; struct CBaseF : FI { }; struct CNodeF { CNodeF *m_pN; FI *m_pF; }; struct CIncF; template <typename T> struct TCOpt { T m_v; }; template <typename T> struct TCTag { }; struct CSelfP { CSelfP *m_p; int m_n; }; struct CStaticF { static FI ms_F; int m_n; }; struct CFnF { FI (*m_pf)(int); }; using FN2 = TCFunction<FI (int)>;
struct CStrP { void *m_p; int m_n; }; struct CStrB { char m_a[16]; char *m_p; }; struct CCnt; template <typename T> struct TCSh { T *m_p; CCnt *m_pC; }; using FNi = TCFunction<int (int)>; struct CImp; struct CPimpl { CImp *m_pI; }; CPimpl fg_Pim(); struct CUsr { void *m_pUser; int m_n; }; struct CPlx { virtual ~CPlx(); }; struct CLnk { CLnk *m_pN; CLnk *m_pP; int m_n; }; template <typename T> struct TCVec { T *m_pT; int m_n; }; struct CDerO : FI { }; CDerO &&fg_Der(); template <typename... T> struct TPk { TPk(TPk &&); }; TPk<int, FI> &&fg_Pk();
FI &&fg_D1(DMibReturnsPart() FI &&_a, CPlainO const & _b);
FI &&fg_D2(DMibReturnsPart() FI &&_a, CStrP const & _b);
FI &&fg_D3(DMibReturnsPart() FI &&_a, CStrB const & _b);
FI &&fg_D4(DMibReturnsPart() FI &&_a, TCActor<CActor> _b);
FI &&fg_D5(DMibReturnsPart() FI &&_a, FNi const & _b);
FI &&fg_D6(DMibReturnsPart() FI &&_a, TCSh<int> _b);
FI &&fg_D7(DMibReturnsPart() FI &&_a, TCSh<FI> _b);
struct CPo { virtual ~CPo(); }; struct CPf final { virtual ~CPf(); int m_n; }; FI &&fg_P1(DMibReturnsPart() FI &&_a, CPo *_b); FI &&fg_P2(DMibReturnsPart() FI &&_a, CPo const &_b); FI &&fg_P3(DMibReturnsPart() FI &&_a, CPf *_b); inline CPo g_Po;
FI &&fg_D8(DMibReturnsPart() FI &&_a, CPimpl const & _b);
FI &&fg_D9(DMibReturnsPart() FI &&_a, CCtx * _b);
FI &&fg_D10(DMibReturnsPart() FI &&_a, CCtx & _b);
FI &&fg_D11(DMibReturnsPart() FI &&_a, void * _b);
FI &&fg_D12(DMibReturnsPart() FI &&_a, void const * _b);
FI &&fg_D13(DMibReturnsPart() FI &&_a, void ** _b);
FI &&fg_D14(DMibReturnsPart() FI &&_a, CUsr const & _b);
FI &&fg_D15(DMibReturnsPart() FI &&_a, TCOpt<void *> _b);
FI &&fg_D16(DMibReturnsPart() FI &&_a, CPl * _b);
FI &&fg_D17(DMibReturnsPart() FI &&_a, char const * _b);
FI &&fg_D18(DMibReturnsPart() FI &&_a, unsigned char * _b);
FI &&fg_D19(DMibReturnsPart() FI &&_a, int _b);
FI &&fg_D20(DMibReturnsPart() FI &&_a, CLnk const & _b);
FI &&fg_D21(DMibReturnsPart() FI &&_a, TCVec<int> const & _b);
FI &&fg_D22(DMibReturnsPart() FI &&_a, TCVec<FI> && _b);
FI &&fg_D23(DMibReturnsPart() FI &&_a, CDerO && _b);
FI &&fg_D24(DMibReturnsPart() FI &&_a, TPk<int, FI> && _b);
TCActor<CActor> fg_Act();
struct A : CPhaseActor {
FI v01() { int _p = 0; co_await fg_P1(BF, nullptr); co_return 0; } // W the address of a polymorphic class
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: '_p' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that {{.*}}
FI v02() { int _p = 0; co_await fg_P2(BF, g_Po); co_return 0; } // W by reference
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: '_p' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that {{.*}}
FI v03() { int _p = 0; co_await fg_P3(BF, nullptr); co_return 0; } // C final
};
