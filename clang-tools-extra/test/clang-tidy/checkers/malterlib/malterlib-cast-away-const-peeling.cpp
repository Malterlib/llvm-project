// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// PROPOSAL §2.2 "Peeling", a closed list: each row peeled to a root that is
// justified (C), and the same row peeled to one that isn't (W).
#include "malterlib-cast-away-const.h"

struct CBase { int m_Base = 0; };
struct CDerived : CBase { int m_Own = 0; };
DMibReturnsPart() int const &fg_Part(DMibReturnsPart() int const &_Value);
int const &fg_Plain(int const &_Value);
struct CBox
{
	DMibReturnsPart() int const &f_Get() const;
	DMibReturnsPart(m_Value) int const *f_Member() const;
	int const &f_Plain() const;
	int m_Value = 0;
	int &m_rRef = g_Int;
	int const *m_pConst = nullptr;
	int *m_pMutable = nullptr;
};
bool fg_Flag();
void fg_TakeRvalue(int &&_Value);

void fg_Parentheses(int const &_r)
{
	int Local = 0;
	const_cast<int &>(((static_cast<int const &>(Local)))) = 1; // C parentheses and a cast to more const
	const_cast<int &>((_r)) = 1; // W
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: const is taken away here from what '_r' refers to, which its callers may give as const; declare '_r' DMibCastsAwayConst so that they give only what ma{{.*}}
}
void fg_ToBase(CDerived const &_r)
{
	CDerived Local;
	const_cast<CBase &>(static_cast<CBase const &>(Local)).m_Base = 1; // C to a base
	const_cast<CBase &>(static_cast<CBase const &>(_r)).m_Base = 1; // W
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: const is taken away here from what '_r' refers to, which its callers may give as const; declare '_r' DMibCastsAwayConst so that they give only what ma{{.*}}
}
void fg_VoidPointer(int const *_p)
{
	int Local = 0;
	*static_cast<int *>(const_cast<void *>(static_cast<void const *>(&Local))) = 1; // C to `void const *`
	*static_cast<int *>(const_cast<void *>(static_cast<void const *>(_p))) = 1; // W
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: const is taken away here from what '_p' points to, which its callers may give as const; declare '_p' DMibCastsAwayConst so that they give only what ma{{.*}}
	*reinterpret_cast<int *>(const_cast<char *>(reinterpret_cast<char const *>(&Local))) = 1; // C reinterpret_cast between pointer types
	*reinterpret_cast<int *>(const_cast<char *>(reinterpret_cast<char const *>(_p))) = 1; // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: const is taken away here from what '_p' points to, which its callers may give as const; declare '_p' DMibCastsAwayConst so that they give only what ma{{.*}}
}
void fg_SiteInOperand(int const *_p, int *_pMutable)
{
	*const_cast<int *>(const_cast<int const *>(_pMutable)) = 1; // C a cast that is a site itself: its operand
	*const_cast<int *>((int const *)(int *)_p) = 1; // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from what '_p' points to, which its callers may give as const; declare '_p' DMibCastsAwayConst so that they give only what ma{{.*}}
}
void fg_IntegerArithmetic(int const *_p, int *_pMutable)
{
	*(int *)(((umint)_pMutable | 1) & ~umint(1)) = 1; // C integer arithmetic with constants, then a pointer
	*(int *)(((umint)_p | 1) & ~umint(1)) = 1; // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from what '_p' points to, which its callers may give as const; declare '_p' DMibCastsAwayConst so that they give only what ma{{.*}}
}
void fg_AddressAndDeref(int const &_r)
{
	int Local = 0;
	*const_cast<int *>(&*&static_cast<int const &>(Local)) = 1; // C `&*E`, `*&E`
	*const_cast<int *>(&*&_r) = 1; // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from what '_r' refers to, which its callers may give as const; declare '_r' DMibCastsAwayConst so that they give only what ma{{.*}}
	*const_cast<int *>(std::addressof(static_cast<int const &>(Local))) = 1; // C std::addressof
	*const_cast<int *>(__builtin_addressof(_r)) = 1; // W __builtin_addressof
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from what '_r' refers to, which its callers may give as const; declare '_r' DMibCastsAwayConst so that they give only what ma{{.*}}
}
void fg_Moves(int const &_r)
{
	int Local = 0;
	fg_TakeRvalue(const_cast<int &&>(fg_Move(std::as_const(Local)))); // C a move, std::as_const
	fg_TakeRvalue(const_cast<int &&>(fg_Move(_r))); // W
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: const is taken away here from what '_r' refers to, which its callers may give as const; declare '_r' DMibCastsAwayConst so that they give only what ma{{.*}}
	fg_TakeRvalue(const_cast<int &&>(static_cast<int const &&>(Local))); // C static_cast<T &&>
}
void fg_PointerArithmetic(int const *_p)
{
	int Array[4] = {};
	*const_cast<int *>(static_cast<int const *>(Array) + 1) = 1; // C pointer arithmetic, an array
	*const_cast<int *>(_p + 1) = 1; // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from what '_p' points to, which its callers may give as const; declare '_p' DMibCastsAwayConst so that they give only what ma{{.*}}
	const_cast<int *>(static_cast<int const *>(Array))[1] = 1; // C `p[i]`
	*const_cast<int *>(&_p[1]) = 1; // W `&p[i]`
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from what '_p' points to, which its callers may give as const; declare '_p' DMibCastsAwayConst so that they give only what ma{{.*}}
}
void fg_Members(CBox const &_Box, CBox *_pBox)
{
	CBox Local;
	const_cast<int &>(static_cast<CBox const &>(Local).m_Value) = 1; // C E.m of a by-value member
	const_cast<int &>(_Box.m_Value) = 1; // W
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: const is taken away here from what '_Box' refers to, which its callers may give as const; declare '_Box' DMibCastsAwayConst so that they give only wha{{.*}}
	const_cast<int &>(static_cast<CBox const *>(_pBox)->m_Value) = 1; // C E->m
	*const_cast<int *>(_Box.m_pConst) = 1; // W a pointer member is a root itself
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from what 'm_pConst' points to, which it may have been given as const; take the const away where it is given its value, or de{{.*}}
	*const_cast<int *>(static_cast<int const *>(_Box.m_pMutable)) = 1; // C a pointer member to non-const
	const_cast<int &>(static_cast<int const &>(_Box.m_rRef)) = 1; // C a reference member to non-const
}
void fg_Conditional(int const &_r)
{
	int Local = 0;
	int Other = 0;
	const_cast<int &>(fg_Flag() ? static_cast<int const &>(Local) : Other) = 1; // C both arms
	const_cast<int &>(fg_Flag() ? static_cast<int const &>(Local) : _r) = 1; // W one arm
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: const is taken away here from what '_r' refers to, which its callers may give as const; declare '_r' DMibCastsAwayConst so that they give only what ma{{.*}}
	const_cast<int &>((fg_Flag(), static_cast<int const &>(Local))) = 1; // C the comma's right side
	const_cast<int &>((Local = 1, _r)) = 1; // W
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: const is taken away here from what '_r' refers to, which its callers may give as const; declare '_r' DMibCastsAwayConst so that they give only what ma{{.*}}
	*const_cast<int *>(({ static_cast<int const *>(&Local); })) = 1; // C a statement expression's value
	*const_cast<int *>(({ &_r; })) = 1; // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from what '_r' refers to, which its callers may give as const; declare '_r' DMibCastsAwayConst so that they give only what ma{{.*}}
}
void fg_ReferenceLocal(int const &_r)
{
	int Local = 0;
	int const &rLocal = Local;
	const_cast<int &>(rLocal) = 1; // C a reference local: its initializer
	int const &rParameter = _r;
	const_cast<int &>(rParameter) = 1; // W
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: const is taken away here from what '_r' refers to, which its callers may give as const; declare '_r' DMibCastsAwayConst so that they give only what ma{{.*}}
}
void fg_PointerLocal(int const *_p)
{
	int Local = 0;
	int const *pOnce = &Local;
	*const_cast<int *>(pOnce) = 1; // C written only by its initializer
	int const *pParameter = _p;
	*const_cast<int *>(pParameter) = 1; // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from what '_p' points to, which its callers may give as const; declare '_p' DMibCastsAwayConst so that they give only what ma{{.*}}
	int const *const pConst = &Local;
	*const_cast<int *>(pConst) = 1; // C declared const
	int const *pTwice = &Local;
	pTwice = &Local;
	*const_cast<int *>(pTwice) = 1; // W written again
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from what 'pTwice' points to, which it may have been given as const; take the const away where it is given its value, or decl{{.*}}
	int const *pStepped = &Local;
	++pStepped;
	*const_cast<int *>(pStepped - 1) = 1; // W stepped
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from what 'pStepped' points to, which it may have been given as const; take the const away where it is given its value, or de{{.*}}
	int const *pTaken = &Local;
	int const **ppTaken = &pTaken;
	(void)ppTaken;
	*const_cast<int *>(pTaken) = 1; // W its address taken
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from what 'pTaken' points to, which it may have been given as const; take the const away where it is given its value, or decl{{.*}}
	int const *pBound = &Local;
	int const *&rpBound = pBound;
	(void)rpBound;
	*const_cast<int *>(pBound) = 1; // W a non-const reference bound to it
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from what 'pBound' points to, which it may have been given as const; take the const away where it is given its value, or decl{{.*}}
	int const *pCaptured = &Local;
	[&] { (void)pCaptured; }();
	*const_cast<int *>(pCaptured) = 1; // W captured by reference
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from what 'pCaptured' points to, which it may have been given as const; take the const away where it is given its value, or d{{.*}}
	int const *pCopied = &Local;
	[pCopied] { (void)pCopied; }();
	*const_cast<int *>(pCopied) = 1; // C captured by copy only
	int const *pNoValue;
	pNoValue = &Local;
	*const_cast<int *>(pNoValue) = 1; // W given its value by an assignment
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from what 'pNoValue' points to, which it may have been given as const; take the const away where it is given its value, or de{{.*}}
}
void fg_ReturnsPart(int const &_r, CBox const &_Box)
{
	int Local = 0;
	const_cast<int &>(fg_Part(Local)) = 1; // C DMibReturnsPart() on a parameter
	const_cast<int &>(fg_Part(_r)) = 1; // W
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: const is taken away here from what '_r' refers to, which its callers may give as const; declare '_r' DMibCastsAwayConst so that they give only what ma{{.*}}
	const_cast<int &>(fg_Plain(Local)) = 1; // W not declared so
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: const is taken away here from what 'fg_Plain' returns, which isn't declared to be a part of what it is given (DMibReturnsPart), so what it is can't be{{.*}}
	CBox Box;
	const_cast<int &>(Box.f_Get()) = 1; // C on its object
	const_cast<int &>(_Box.f_Get()) = 1; // W
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: const is taken away here from what '_Box' refers to, which its callers may give as const; declare '_Box' DMibCastsAwayConst so that they give only wha{{.*}}
	*const_cast<int *>(Box.f_Member()) = 1; // C DMibReturnsPart(Member)
	*const_cast<int *>(_Box.f_Member()) = 1; // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from what '_Box' refers to, which its callers may give as const; declare '_Box' DMibCastsAwayConst so that they give only wha{{.*}}
	const_cast<int &>(Box.f_Plain()) = 1; // W not declared so
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: const is taken away here from what 'f_Plain' returns, which isn't declared to be a part of what it is given (DMibReturnsPart), so what it is can't be {{.*}}
}
void fg_Closure(int const &_r)
{
	int Local = 0;
	int const &rLocal = Local;
	[&] { const_cast<int &>(rLocal) = 1; }(); // W captured: a root declaration, not peeled across the closure
// CHECK-MESSAGES: :[[@LINE-1]]:8: warning: const is taken away here from what 'rLocal' refers to, which it may have been given as const; take the const away where it is given its value, or decl{{.*}}
	[&] { const_cast<int &>(static_cast<int const &>(Local)) = 1; }(); // C captured by reference, non-const
	[&] { const_cast<int &>(_r) = 1; }(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:8: warning: const is taken away here from what '_r' refers to, which it may have been given as const; take the const away where it is given its value, or declare {{.*}}
	[Local] { const_cast<int &>(Local) = 1; }(); // W a copy the lambda's call operator has as const (STOP 5)
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: const is taken away here from 'Local', a copy the lambda captured, which its call operator has as const; declare the lambda mutable, or keep the const{{.*}}
	[Local]() mutable { const_cast<int &>(static_cast<int const &>(Local)) = 1; }(); // C
}
