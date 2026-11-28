// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-reference-parameter %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 324, static-storage 1-7: of a DMibStaticStorage parameter, calls and
// constructions are boundaries decided by the declaration, and a borrowed
// value may live only in a tracked local (lines marked // W must warn, // C
// must stay clean).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Wait();
struct CDerived { int const *m_pValue = nullptr; };
struct CView { CView(struct CHolder const &_Holder); CView(NMib::NContainer::TCVector<int> const &_Vector); int const *m_pData; };
struct CHolder
{
	int m_Value = 0;
	int *m_pValue = nullptr;
	int const *m_pOther = nullptr;
	NMib::NContainer::TCVector<int> m_Vector;
	CDerived m_Derived;
	DMibReturnsPart() int &f_Part();
};
int &fg_FrontPart(DMibReturnsPart() NMib::NContainer::TCVector<int> const &_Vector);
int *fg_IdNoBody(int *_p);
int const &fg_ValueOf(int const *_p);
int &fg_Ref(int &_Value);
void fg_Out(CHolder const *_pHolder, int *&_pOut);
int *g_pKept;
struct CKeeper { int *m_pKept = nullptr; };
CKeeper g_Keeper;

// 1: a DMibReturnsPart callee's result can be an owner's entry.
TCFuture<int> fg_PartEntry(DMibStaticStorage CHolder const *_pHolder) // W
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: TCFuture coroutine 'fg_PartEntry' uses '_pHolder' after a su{{.*}}
{
	int &r = fg_FrontPart(_pHolder->m_Vector);
	co_await fg_Wait();
	co_return r;
}
// 2: a call given a borrowed value gives a borrowed result, by its
// declaration; also a lambda called in place.
TCFuture<int> fg_GivenBorrowed(DMibStaticStorage CHolder const *_pHolder) // W
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: TCFuture coroutine 'fg_GivenBorrowed' uses '_pHolder' after {{.*}}
{
	int *q = fg_IdNoBody(_pHolder->m_pValue);
	co_await fg_Wait();
	co_return *q;
}
TCFuture<int> fg_ValueOfBorrowed(DMibStaticStorage CHolder const *_pHolder) // W
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: TCFuture coroutine 'fg_ValueOfBorrowed' uses '_pHolder' afte{{.*}}
{
	int const &r = fg_ValueOf(_pHolder->m_pOther);
	int &q = fg_Ref(*_pHolder->m_pValue);
	co_await fg_Wait();
	co_return r + q;
}
TCFuture<int> fg_InPlace(DMibStaticStorage CHolder const *_pHolder) // W
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: TCFuture coroutine 'fg_InPlace' uses '_pHolder' after a susp{{.*}}
{
	int *p = [&] { return _pHolder->m_pValue; }();
	co_await fg_Wait();
	co_return *p;
}
// 3: a constructor given the referent.
TCFuture<int> fg_Construct(DMibStaticStorage CHolder const *_pHolder) // W
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: TCFuture coroutine 'fg_Construct' uses '_pHolder' after a su{{.*}}
{
	CView View(*_pHolder);
	CView Other(_pHolder->m_Vector);
	co_await fg_Wait();
	co_return *View.m_pData + *Other.m_pData;
}
// 4: stored where it isn't followed: reported where stored.
TCFuture<int> fg_Store(DMibStaticStorage CHolder const *_pHolder) // W (round 325: F, the type rule, as not annotated when not deeply static) used, as stored, only before a suspension
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: TCFuture coroutine 'fg_Store' uses '_pHolder' after a suspen{{.*}}
{
	g_pKept = _pHolder->m_pValue; // C (round 325: F, the type rule, as not annotated when not deeply static)
	co_await fg_Wait();
	co_return 0;
}
TCFuture<int> fg_StoreMember(DMibStaticStorage CHolder const *_pHolder) // C
{
	g_Keeper.m_pKept = _pHolder->m_pValue; // C (round 325: F, the type rule, as not annotated when not deeply static)
	co_return 0;
}
TCFuture<int> fg_OutParameter(DMibStaticStorage CHolder const *_pHolder) // C
{
	int *p = nullptr;
	fg_Out(_pHolder, p); // C (round 325: F, the type rule, as not annotated when not deeply static)
	co_return 0;
}
// 5: the captures of a lambda coroutine are tracked like its locals.
inline auto g_fCaptures = [p = static_cast<int *>(nullptr)](DMibStaticStorage CHolder const *_pHolder) mutable -> TCFuture<int> // W
// CHECK-MESSAGES: :[[@LINE-1]]:94: warning: TCFuture coroutine 'operator()' uses '_pHolder' after a susp{{.*}}
{
	p = _pHolder->m_pValue;
	co_await fg_Wait();
	co_return *p;
};
// 6: a borrowed local captured by reference.
TCFuture<int> fg_ByReference(DMibStaticStorage CHolder const *_pHolder) // W (round 325: F, the type rule, as not annotated when not deeply static)
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: TCFuture coroutine 'fg_ByReference' uses '_pHolder' after a {{.*}}
{
	int *p = _pHolder->m_pValue;
	auto fGet = [&] { return *p; }; // C (round 325: F, the type rule, as not annotated when not deeply static)
	co_await fg_Wait();
	co_return fGet();
}
// 7: a copy assignment of a record that can refer borrows like a copy.
TCFuture<int> fg_CopyAssigned(DMibStaticStorage CHolder const *_pHolder) // C (round 325: F, the type rule, as not annotated when not deeply static)
{
	CDerived Derived;
	Derived = _pHolder->m_Derived;
	co_await fg_Wait();
	co_return *Derived.m_pValue;
}
// Accepted: a value that can't refer, the referent itself.
TCFuture<int> fg_Values(DMibStaticStorage CHolder const *_pHolder) // W (round 325: F, the type rule, as not annotated when not deeply static)
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: TCFuture coroutine 'fg_Values' uses '_pHolder' after a suspe{{.*}}
{
	int Value = *_pHolder->m_pValue;
	CHolder const *pAlias = _pHolder;
	co_await fg_Wait();
	co_return Value + pAlias->m_Value;
}
