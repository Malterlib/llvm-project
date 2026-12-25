// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs -Wno-undefined-internal
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs -Wno-undefined-internal

// The option KeptConstParameters and a local of the function (local lifetime): a view of it (its address, a
// reference to it or to a part of it, what holds one: a closure that captures it, an object that keeps it) held
// where it can be read after the local ended is reported. That is a holder outside the function's own storage (a
// member, a global, what a parameter's referent or a pointer points to, what a shared, weak or unique owner owns,
// a capture of a closure that leaves), what is returned, or a local of the function declared in a scope that
// encloses the viewed local's. A local declared in the same scope (before or after it) or in an inner one ends
// no later: only its destructor runs after. A holder copied out of the function carries what it holds.
// W: reported with the option; C: clean. With the option off nothing here is reported.
#include "malterlib-actor-phase.h"
#include "malterlib-async-destroy.h"
#include "malterlib-runs-in-place.h"
struct CD { int m_V = 0; CD const *m_pNext = nullptr; };
struct CView { CD const *m_p = nullptr; };
inline CD const *g_p = nullptr;
inline int const *g_pInt = nullptr;
inline CView g_View;
NMib::NContainer::TCVector<CD> fg_Ds();
int fUse(CView const &_View);
int fUseMap(NMib::NContainer::TCMap<int, CD const *> const &_Map);
template <typename tf_FFunction> void fg_KeepFunction(tf_FFunction &&_fFunction) { static tf_FFunction s_fFunction = static_cast<tf_FFunction &&>(_fFunction); (void)s_fFunction; }
template <typename tf_FFunction> void fg_RunHere(DMibRunsGivenFunctionInPlace tf_FFunction &&_fFunction) { _fFunction(); }

// The holder ends no later than the viewed local (B's L1): declared after it in the same scope (Repository.cpp:5327,
// through a subscript that doesn't declare where its result comes from: it designates its object), in an inner
// scope (Repository_List.cpp:124), before it in the same scope; a local struct, a local pointer, a closure only
// called, a closure given to a parameter that runs it in place, a local recursion.
int a1() { auto Ds = fg_Ds(); NMib::NContainer::TCMap<int, CD const *> All; for (auto &D : Ds) All[D.m_V] = &D; return fUseMap(All); } // C
int a2() { auto Ds = fg_Ds(); int R = 0; for (int i = 0; i < 2; ++i) { NMib::NContainer::TCMap<int, CD const *> Sorted; for (auto &D : Ds) Sorted[D.m_V] = &D; R += fUseMap(Sorted); } return R; } // C
int a3() { NMib::NContainer::TCMap<int, CD const *> All; auto Ds = fg_Ds(); for (auto &D : Ds) All[D.m_V] = &D; return fUseMap(All); } // C
int a4() { auto Ds = fg_Ds(); NMib::NContainer::TCMap<int, CD const *> All; for (auto &D : Ds) { auto &Slot = All[D.m_V]; Slot = &D; } return fUseMap(All); } // C
int a5() { CView View; CD Local; View.m_p = &Local; return fUse(View); } // C
int a6() { CD Local; CD const *p = &Local; return p->m_V; } // C
int a7() { CD Local; auto f = [&] { return Local.m_V; }; return f(); } // C
int a8() { CD Local; fg_RunHere([&] { (void)Local; }); return 0; } // C
int a9() { NMib::NContainer::TCVector<int> Deps; NMib::NFunction::TCFunction<void (int)> fRec = [&](int _n) { (void)Deps; if (_n) fRec(_n - 1); }; fRec(3); return 0; } // C
struct CBuilder { void f_Add(DMibKeepsArgument CD const *_p); int f_Build(); };
int a10() { CBuilder Builder; CD Local; Builder.f_Add(&Local); return Builder.f_Build(); } // C
NMib::NConcurrency::TCFuture<int> a11() { CD Local; co_return co_await [&]() -> NMib::NConcurrency::TCFuture<int> { co_return Local.m_V; }(); } // C
// Locals declared before the async destroy guard that keeps them (B's L2): its cleanup runs, and is awaited, when the
// scope ends; also a coroutine closure given to it directly.
NMib::NFunction::TCFunction<NMib::NConcurrency::TCFuture<int> ()> fg_MakeHook(DMibKeepsArgument CD const &_D, DMibKeepsArgument bool &o_bFlag);
NMib::NConcurrency::TCFuture<int> b1() { CD Local; bool bFlag = false; auto Restore = co_await NReal::fg_AsyncDestroy(fg_MakeHook(Local, bFlag)); co_return 0; } // W a free function that keeps what it is given, by reference as by address, keeps it somewhere the caller can't see
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:131: warning: 'Local' ends with its scope, but what is kept here refers to it{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:138: warning: 'bFlag' ends with its scope, but what is kept here refers to it{{.*}}
NMib::NFunction::TCFunction<NMib::NConcurrency::TCFuture<int> ()> fg_MakeHookHeld(DMibKeepsArgument DMibReturnsPart() CD const &_D, DMibKeepsArgument DMibReturnsPart() bool &o_bFlag);
NMib::NConcurrency::TCFuture<int> b1b() { CD Local; bool bFlag = false; auto Restore = co_await NReal::fg_AsyncDestroy(fg_MakeHookHeld(Local, bFlag)); co_return 0; } // C the hook that holds them is the result, kept by the guard declared after them
NMib::NConcurrency::TCFuture<int> b2() { CD Local; bool bFlag = false; auto Restore = co_await NReal::fg_AsyncDestroy([&]() -> NMib::NConcurrency::TCFuture<int> { bFlag = Local.m_V != 0; co_return 0; }); co_return 0; } // C
NMib::NConcurrency::TCFuture<int> b3(CD const &_D) { auto Restore = co_await NReal::fg_AsyncDestroy([&]() -> NMib::NConcurrency::TCFuture<int> { co_return _D.m_V; }); co_return 0; } // C the same of a parameter (reported before)

// (i) A holder declared in a scope enclosing the viewed local's, read after it ended.
int i1() { CD const *p = nullptr; { CD Local; p = &Local; } return p->m_V; } // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:51: warning: 'Local' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'Local''s and can be read after 'Local' ends; keep it only in what ends no later than 'Local' [malterlib-actor-phase]
int i2() { NMib::NContainer::TCMap<int, CD const *> All; { auto Ds = fg_Ds(); for (auto &D : Ds) All[D.m_V] = &D; } return fUseMap(All); } // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:111: warning: 'Ds' ends with its scope, but what refers to it is kept here in 'All'{{.*}}
int i3() { NMib::NFunction::TCFunction<int ()> f; { CD Local; f = [&] { return Local.m_V; }; } return f(); } // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:68: warning: 'Local' ends with its scope, but what refers to it is kept here in 'f'{{.*}}
int i4() { NMib::NFunction::TCFunction<int ()> f; { CD Local; auto fLocal = [&] { return Local.m_V; }; f = fLocal; } return f(); } // W through a name of the closure assigned to it
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:78: warning: 'Local' ends with its scope, but what refers to it is kept here in 'f'{{.*}}
int i5() { CView View; { CD Local; View.m_p = &Local; } return fUse(View); } // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:47: warning: 'Local' ends with its scope, but what refers to it is kept here in 'View'{{.*}}
int i6() { CBuilder Builder; for (int i = 0; i < 2; ++i) { CD Local; Builder.f_Add(&Local); } return Builder.f_Build(); } // W an object that keeps it
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:84: warning: 'Local' ends with its scope, but what refers to it is kept here in 'Builder'{{.*}}
int i7() { CD const *p = nullptr; for (int i = 0; i < 2; ++i) { CD Local; p = &Local; (void)p->m_V; p = nullptr; } return 0; } // W by the scopes, not by the reads
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:79: warning: 'Local' ends with its scope, but what refers to it is kept here in 'p'{{.*}}

// (ii) A local closure capturing locals by reference that leaves: stored into a member (a local TCFunction), given to
// a function that keeps it.
struct CHolder { NMib::NFunction::TCFunction<int ()> m_f; };
void j1(CHolder &o_Holder) { CD Local; NMib::NFunction::TCFunction<int ()> fRec = [&] { return Local.m_V; }; o_Holder.m_f = fRec; } // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:84: warning: 'Local' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where it can be read after 'Local' ends, or captured by a closure that leaves); keep it only in what ends no later than 'Local' [malterlib-actor-phase]
void j2(CD const &_D, CHolder &o_Holder) { NMib::NFunction::TCFunction<int ()> fRec = [&] { return _D.m_V; }; o_Holder.m_f = fRec; } // W the same of a parameter (reported before)
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:88: warning: '_D' is given by reference to const{{.*}}is kept here{{.*}}
void j3() { CD Local; fg_KeepFunction([&] { (void)Local; }); } // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:40: warning: 'Local' ends with its scope, but a view of it{{.*}}
// A closure moved into what a call gives back (`fg_OnResume`'s parameter declared DMibReturnsPart()), awaited: the
// awaited value holds it only by declarations (the promise's `await_transform` declared DMibForwardsArgument, the
// awaiter's `await_resume` DMibReturnsPart() in the object form); the scope object is then a local holder judged
// like any other. Undeclared there: the closure leaves. Its result discarded: it ends with the full expression.
struct CTask
{
	struct promise_type
	{
		CTask get_return_object();
		std::suspend_never initial_suspend();
		std::suspend_never final_suspend() noexcept;
		void return_value(int _Value);
		void unhandled_exception();
		template <typename tf_CAwaitable>
		tf_CAwaitable &&await_transform(DMibForwardsArgument tf_CAwaitable &&_Awaitable) { return static_cast<tf_CAwaitable &&>(_Awaitable); }
	};
};
template <typename t_FFunction>
struct TCOnScope
{
	TCOnScope(DMibKeepsArgument t_FFunction const &_fFunction) : m_fFunction(_fFunction) {}
	~TCOnScope() {}
	t_FFunction m_fFunction;
};
template <typename t_FFunction, bool t_bDeclared>
struct TCOnResumeAwaiter
{
	TCOnResumeAwaiter(DMibKeepsArgument t_FFunction &&_fFunction) : m_fFunction(static_cast<t_FFunction &&>(_fFunction)) {}
	bool await_ready() const noexcept { return true; }
	void await_suspend(std::coroutine_handle<>) const noexcept {}
	DMibReturnsPart() TCOnScope<t_FFunction> await_resume() const noexcept requires t_bDeclared { return TCOnScope<t_FFunction>(m_fFunction); }
	TCOnScope<t_FFunction> await_resume() const noexcept requires (!t_bDeclared) { return TCOnScope<t_FFunction>(m_fFunction); }
	t_FFunction m_fFunction;
};
template <typename tf_FFunction>
TCOnResumeAwaiter<tf_FFunction, true> fg_OnResume(DMibReturnsPart() tf_FFunction &&_fFunction) { return TCOnResumeAwaiter<tf_FFunction, true>(static_cast<tf_FFunction &&>(_fFunction)); }
template <typename tf_FFunction>
TCOnResumeAwaiter<tf_FFunction, true> fg_OnResumeUndeclared(tf_FFunction &&_fFunction) { return TCOnResumeAwaiter<tf_FFunction, true>(static_cast<tf_FFunction &&>(_fFunction)); }
template <typename tf_FFunction>
TCOnResumeAwaiter<tf_FFunction, false> fg_OnResumeAwaiterUndeclared(DMibReturnsPart() tf_FFunction &&_fFunction) { return TCOnResumeAwaiter<tf_FFunction, false>(static_cast<tf_FFunction &&>(_fFunction)); }
CTask j4() { CD Local; auto Scope = co_await fg_OnResume([&]() { return Local.m_V; }); co_return 0; } // C
CTask j5(CD const &_D) { auto Scope = co_await fg_OnResume([&]() { return _D.m_V; }); co_return 0; } // C (reported before)
CTask j6() { CD Local; auto Scope = co_await fg_OnResume([&]() { return Local.m_V; }); static auto s_Scope = Scope; co_return 0; } // W the scope kept
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:110: warning: 'Local' ends with its scope, but what is kept here refers to it{{.*}}
CTask j7(CD const &_D) { auto Scope = co_await fg_OnResume([&]() { return _D.m_V; }); static auto s_Scope = Scope; co_return 0; } // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:109: warning: '_D' is given by reference to const{{.*}}is kept here{{.*}}
CTask j8() { CD Local; co_await fg_OnResume([&]() { return Local.m_V; }); co_return 0; } // C its result discarded
CTask j9() { CD Local; auto Scope = co_await fg_OnResumeUndeclared([&]() { return Local.m_V; }); co_return 0; } // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:69: warning: 'Local' ends with its scope, but a view of it{{.*}}
CTask j10() { CD Local; auto Scope = co_await fg_OnResumeAwaiterUndeclared([&]() { return Local.m_V; }); co_return 0; } // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:77: warning: 'Local' ends with its scope, but a view of it{{.*}}
CTask j11(CD const &_D) { auto Scope = co_await fg_OnResumeAwaiterUndeclared([&]() { return _D.m_V; }); co_return 0; } // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:79: warning: '_D' is given by reference to const{{.*}}is kept here{{.*}}

// (iii) A local's address stored into what a shared or weak owner owns (it may outlive the owner: others may own it
// too), local or reached through a parameter, or what a unique owner reached through a member or a parameter owns; a
// pointer to a part of what the owner owns stored into that same object keeps nothing beyond it (A's N2). What a
// LOCAL unique owner owns that it keeps to its scope's end (not released, moved from) ends with it: the local holds
// it, judged by its scope.
struct CAsset { int m_V = 0; };
struct CReleaseAsset { CAsset const *m_pSource = nullptr; };
struct CCached { CReleaseAsset m_Asset; CAsset m_Own; };
template <typename t_CType> struct TCUniquePointer { t_CType *operator -> () const; t_CType &operator * () const; };
NMib::NStorage::TCSharedPointer<CCached> fg_GetCache();
TCUniquePointer<CCached> fg_MakeUnique();
void k1() { auto pOut = fg_GetCache(); CAsset Local; pOut->m_Asset.m_pSource = &Local; } // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:80: warning: 'Local' ends with its scope, but a view of it{{.*}}is kept here (stored where{{.*}}
void k2() { auto pOut = fg_GetCache(); CAsset Local; (*pOut).m_Asset.m_pSource = &Local; } // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:82: warning: 'Local' ends with its scope, but a view of it{{.*}}
void k3(NMib::NStorage::TCSharedPointer<CCached> const &_pOut) { CAsset Local; _pOut->m_Asset.m_pSource = &Local; } // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:107: warning: 'Local' ends with its scope, but a view of it{{.*}}
void k4() { auto pOut = fg_MakeUnique(); CAsset Local; pOut->m_Asset.m_pSource = &Local; } // C a local unique owner, the same scope
inline TCUniquePointer<CCached> g_pMoved;
void k4b() { auto pOut = fg_MakeUnique(); CAsset Local; pOut->m_Asset.m_pSource = &Local; g_pMoved = static_cast<TCUniquePointer<CCached> &&>(pOut); } // W moved out
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:83: warning: 'Local' ends with its scope, but a view of it{{.*}}
void k4c() { auto pOut = fg_MakeUnique(); { CAsset Local; pOut->m_Asset.m_pSource = &Local; } } // W the owner outlives it
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:85: warning: 'Local' ends with its scope, but what refers to it is kept here in 'pOut'{{.*}}
struct CRef { CD const *m_pRef = nullptr; };
TCUniquePointer<CRef> fg_MakeRef();
void k4d(CD const &_D) { auto p = fg_MakeRef(); p->m_pRef = &_D; } // C a parameter's referent in a local unique owner's object
struct CUniqueHolder { TCUniquePointer<CCached> mp_pOut; void f_Set() { CAsset Local; mp_pOut->m_Asset.m_pSource = &Local; } }; // W through a member
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:116: warning: 'Local' ends with its scope, but a view of it{{.*}}
void k5() { auto pOut = fg_GetCache(); pOut->m_Asset.m_pSource = &pOut->m_Own; } // C the same object
struct CKeep { CD const *m_p = nullptr; };
NMib::NStorage::TCSharedPointer<CKeep> fg_MakeKeep();
void k6(CD const &_D) { auto pKeep = fg_MakeKeep(); pKeep->m_p = &_D; } // W a parameter's referent too
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:66: warning: '_D' is given by reference to const{{.*}}is kept here{{.*}}

// (iv) The result of a member function that doesn't declare where it comes from designates its object (the
// conservative assumption, for a local as for a parameter): kept, the local is.
struct CA { int m_x = 0; int const &f_Get() const { return m_x; } };
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:60: warning: 'f_Get' is const, by which callers trust{{.*}}it, or a part of it, is returned here{{.*}}
void l1() { CA Local; g_pInt = &Local.f_Get(); } // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:32: warning: 'Local' ends with its scope, but a view of it{{.*}}
void l2(CA const &_x) { g_pInt = &_x.f_Get(); } // W the same of a parameter (reported before)
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:34: warning: '_x' is given by reference to const{{.*}}is kept here{{.*}}
int l3() { CA Local; int const *p = &Local.f_Get(); return *p; } // C kept in a local only

// Plain forms: kept outside the function, returned; a holder copied out carries what it holds (a holder holding
// nothing, nothing).
void m1() { CD Local; g_p = &Local; } // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:29: warning: 'Local' ends with its scope, but a view of it{{.*}}is kept here (stored where{{.*}}
void m2(CView &o_View) { CD Local; o_View.m_p = &Local; } // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:49: warning: 'Local' ends with its scope, but a view of it{{.*}}
CView m3() { CD Local; CView View; View.m_p = &Local; return View; } // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:62: warning: 'Local' ends with its scope, but a view of it{{.*}}is returned here{{.*}}
void m4() { CD Local; CView View; View.m_p = &Local; g_View = View; } // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:63: warning: 'Local' ends with its scope, but what is kept here refers to it{{.*}}
CView m5() { CView View; return View; } // C
struct CKeeper { CKeeper(DMibKeepsArgument CD const &_D) : m_p(&_D) {} CD const *m_p; };
CKeeper m6() { CD Local; CKeeper Keeper(Local); return Keeper; } // W what the copy carries, not the copied local
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:56: warning: 'Local' ends with its scope{{.*}}is returned here{{.*}}

// A parameter's referent stored into a local's storage through a subscript that doesn't declare where its result
// comes from (the object, by the same assumption): still the call's (reported before).
int n1(CD const &_x) { NMib::NContainer::TCMap<int, CD const *> Local; Local[1] = &_x; return fUseMap(Local); } // C

// A local owner whose ownership leaves before its scope ends (released by a function declared DMibReleasesOwned,
// moved from, of a shared owner copied into what leaves) doesn't end what it owned; one that keeps it to the end does.
namespace NOwned { template <typename t_CType> struct TCUniquePointer { DMibReturnsPart() t_CType *operator -> () const; DMibReturnsPart() t_CType &operator * () const; DMibReturnsPart() t_CType *f_Get() const; DMibReleasesOwned DMibReturnsPart() t_CType *f_Detach(); TCUniquePointer(); TCUniquePointer(TCUniquePointer &&_Other); TCUniquePointer &operator = (TCUniquePointer &&_Other); ~TCUniquePointer(); }; } // an owner by its name (OwnerTypes)
NOwned::TCUniquePointer<CD> fg_MakeOwned();
NMib::NStorage::TCSharedPointer<CD> fg_MakeShared();
struct COwners
{
	NOwned::TCUniquePointer<CD> mp_pD;
	CD *mp_p = nullptr;
	NMib::NStorage::TCSharedPointer<CD> mp_pShared;
	CD *f_Detached() { auto pNew = fg_MakeOwned(); return pNew.f_Detach(); } // C released
	CD &f_Moved() { auto pNew = fg_MakeOwned(); CD &Ref = *pNew; mp_pD = static_cast<NOwned::TCUniquePointer<CD> &&>(pNew); return Ref; } // C moved into a member
	void f_Shared() { auto pOwner = fg_MakeShared(); mp_p = pOwner.f_Get(); mp_pShared = pOwner; } // C a shared owner copied into a member
	void f_Kept() { auto pNew = fg_MakeOwned(); mp_p = pNew.f_Get(); } // W never released
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:53: warning: 'pNew' ends with its scope, but what a call gives back of it{{.*}}
};

// A call's result by value that can't carry a view (by its instantiated type) designates nothing; a pointer by value
// given of a reference to a pointer is what that pointer points to.
namespace NMin
{
	template <typename t_CType> struct TCNoReference { using CType = t_CType; };
	template <typename t_CType> struct TCNoReference<t_CType &> { using CType = t_CType; };
	template <typename tf_CFirst, typename tf_CSecond>
	typename TCNoReference<tf_CFirst>::CType fg_Min(tf_CFirst &&_First, tf_CSecond &&_Second) { if (_First < _Second) return NMib::fg_Forward<tf_CFirst>(_First); return NMib::fg_Forward<tf_CSecond>(_Second); }
	inline unsigned long g_Len = 0;
	void q1() { unsigned long NewLen = 1; unsigned long Current = 3; unsigned long Old = fg_Min(NewLen, Current); g_Len = Old; } // C
	void q2() { unsigned long NewLen = 1; unsigned long Current = 3; g_Len = fg_Min(NewLen, Current); } // C
	void q3() { CD A; CD B; CD *pA = &A; CD *pB = &B; g_p = fg_Min(pA, pB); } // W what the pointers point to
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:58: warning: 'A' ends with its scope, but a view of it{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:58: warning: 'B' ends with its scope, but a view of it{{.*}}
}

// What a pointer element of a local container points to isn't a part of it (Repository_List.cpp:124's values).
NMib::NContainer::TCVector<CD const *> fg_Pointers();
void r1() { auto Pointers = fg_Pointers(); for (auto *pD : Pointers) g_p = pD; } // C
inline CD const *const *g_ppD = nullptr;
void r2() { auto Pointers = fg_Pointers(); for (auto const &pD : Pointers) g_ppD = &pD; } // W the element itself
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:84: warning: 'Pointers' ends with its scope{{.*}}
