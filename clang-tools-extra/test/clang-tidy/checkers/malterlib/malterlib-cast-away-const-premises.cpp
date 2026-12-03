// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs -fblocks

// The premises the rule relies on (tools/cast-away/STATE.md "Premises"), each
// with the language feature that could falsify it.
#include "malterlib-cast-away-const.h"

void fg_Slot(int const *&_rp);
void fg_SlotPointer(int const **_pp);

// P1: "a pointer local written only by its initializer" is told by a
// syntactic scan. Every way to write a local besides an assignment makes it
// not peel; a read in each form keeps it peeling.
void fg_WrittenOnce(int const *_p)
{
	int Local = 0;
	int const *pAssigned = &Local; pAssigned = _p;
	*const_cast<int *>(pAssigned) = 1; // W an assignment
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from what 'pAssigned' points to, which it may have been given as const; take the const away where it is given its value, or d{{.*}}
	int const *pCompound = &Local; pCompound += 0;
	*const_cast<int *>(pCompound) = 1; // W a compound assignment
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from what 'pCompound' points to, which it may have been given as const; take the const away where it is given its value, or d{{.*}}
	int const *pDecremented = &Local; pDecremented--;
	*const_cast<int *>(pDecremented) = 1; // W a step
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from what 'pDecremented' points to, which it may have been given as const; take the const away where it is given its value, o{{.*}}
	int const *pAddressOf = &Local; fg_SlotPointer(std::addressof(pAddressOf));
	*const_cast<int *>(pAddressOf) = 1; // W std::addressof
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from what 'pAddressOf' points to, which it may have been given as const; take the const away where it is given its value, or {{.*}}
	int const *pSlot = &Local; fg_Slot(pSlot);
	*const_cast<int *>(pSlot) = 1; // W a non-const reference parameter
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from what 'pSlot' points to, which it may have been given as const; take the const away where it is given its value, or decla{{.*}}
	int const *pSwapped = &Local; int const *pOther = _p; std::swap(pSwapped, pOther);
	*const_cast<int *>(pSwapped) = 1; // W std::swap binds a non-const reference
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from what 'pSwapped' points to, which it may have been given as const; take the const away where it is given its value, or de{{.*}}
	int const *pCast = &Local; const_cast<int const *&>(pCast) = _p;
	*const_cast<int *>(pCast) = 1; // W written through a cast of itself
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from what 'pCast' points to, which it may have been given as const; take the const away where it is given its value, or decla{{.*}}
	int const *pDefault = &Local; [&] { pDefault = _p; }();
	*const_cast<int *>(pDefault) = 1; // W a default by-reference capture
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from what 'pDefault' points to, which it may have been given as const; take the const away where it is given its value, or de{{.*}}
	int const *pInit = &Local; [&rInit = pInit] { rInit = nullptr; }();
	*const_cast<int *>(pInit) = 1; // W an init-capture by reference
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from what 'pInit' points to, which it may have been given as const; take the const away where it is given its value, or decla{{.*}}
	int const *pBlock = &Local; __block int const *pByRef = &Local; ^{ pByRef = nullptr; }();
	*const_cast<int *>(pByRef) = 1; // W a block's __block variable
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from what 'pByRef' points to, which it may have been given as const; take the const away where it is given its value, or decl{{.*}}
	*const_cast<int *>(pBlock) = 1; // C only read
	int const *pAsm = &Local; asm volatile("" : "+r"(pAsm)); // W an asm statement isn't classified: given a pointer to const, reported
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: a pointer to const is given here to GCCAsmStmt, which the check doesn't analyse, so what it does with its const can't be told; give it a pointer to no{{.*}}
	*const_cast<int *>(pAsm) = 1; // W an asm output
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from what 'pAsm' points to, which it may have been given as const; take the const away where it is given its value, or declar{{.*}}
	int const *pRead = &Local;
	int const *pCopy = pRead; (void)pCopy; (void)sizeof(pRead); (void)pRead; if (pRead) {}
	*const_cast<int *>(pRead) = 1; // C only read
}

// P2: "made const again is safe because a callee that takes the const away is
// itself a site": its own body is judged, a pointer to it is reported where it
// is formed, an override may not add the annotation.
void fg_Callee(int const &_Value) { const_cast<int &>(_Value) = 1; } // W the callee's own site
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: const is taken away here from what '_Value' refers to, which its callers may give as const; declare '_Value' DMibCastsAwayConst so that they give only{{.*}}
void fg_DeclaredCallee(DMibCastsAwayConst int const &_Value) { const_cast<int &>(_Value) = 1; } // C
void fg_Caller()
{
	int const Value = 0;
	fg_Callee(Value); // C made const again here; the callee is reported
	void (*fPointer)(int const &) = &fg_DeclaredCallee; // W a pointer to it
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: a pointer to 'fg_DeclaredCallee', which takes the const away from what it is given, can call it with what isn't verified to allow it; call it directly{{.*}}
	fPointer(Value);
	fg_DeclaredCallee(Value); // W a const object
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: '_Value' of 'fg_DeclaredCallee' is declared DMibCastsAwayConst, so what is given to it may be changed, but here it is given 'Value', which is declared{{.*}}
}

// P3: "a DMibReturnsPart() call returns its argument". This check trusts the
// declaration; malterlib-actor-phase verifies the body (list E). A body that
// returns something else is the other check's report, not this one's.
DMibReturnsPart() int const &fg_Lying(DMibReturnsPart() int const &_Value) { (void)_Value; return gc_Int; }
void fg_Trusted()
{
	int Local = 0;
	const_cast<int &>(fg_Lying(Local)) = 1; // C trusted here: writes gc_Int (a limit of this check alone)
}

// P4: "a by-value member is as const as its object": a mutable member, a
// reference member, a pointer member and a const member are roots of their own.
struct CMembers
{
	mutable int m_Mutable = 0;
	int const m_Const = 0;
	int &m_rRef = g_Int;
	int const *m_pConst = &gc_Int;
	void f_Const() const
	{
		const_cast<int &>(static_cast<int const &>(m_Mutable)) = 1; // C mutable: held without const
		const_cast<int &>(m_rRef) = 1; // C a reference member to non-const
		*const_cast<int *>(m_pConst) = 1; // W a pointer member to const
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: const is taken away here from what 'm_pConst' points to, which it may have been given as const; take the const away where it is given its value, or de{{.*}}
	}
	void f_Mutable() { const_cast<int &>(m_Const) = 1; } // W a const member of a non-const object
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: const is taken away here from 'm_Const', which is declared const, so changing it through what is made here is undefined; declare it without const, or {{.*}}
};

// P5: "an object declared const can't be changed", so it is reported whatever
// is annotated; a mutable member of it is the exception the language makes.
struct CHolder { mutable int m_Count = 0; int m_Value = 0; };
inline CHolder const gc_Holder;
void fg_ConstObject()
{
	const_cast<int &>(static_cast<int const &>(gc_Holder.m_Count)) = 1; // C a mutable member of a const object
	const_cast<int &>(gc_Holder.m_Value) = 1; // W
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: const is taken away here from 'gc_Holder', which is declared const, so changing it through what is made here is undefined; declare it without const, o{{.*}}
}

// P6: "the consumption walk sees the whole use": a use the walk can't follow
// is not a consumption.
struct CPairOf { int m_First = 0; int m_Second = 0; };
void fg_Uses(int const &_r, CPairOf const &_Pair)
{
	auto &[First, Second] = const_cast<CPairOf &>(_Pair); // W kept in a binding
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: const is taken away here from what '_Pair' refers to, which its callers may give as const; declare '_Pair' DMibCastsAwayConst so that they give only w{{.*}}
	(void)First, (void)Second;
	[&rCaptured = const_cast<int &>(_r)] { (void)rCaptured; }(); // W kept in a capture
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: const is taken away here from what '_r' refers to, which its callers may give as const; declare '_r' DMibCastsAwayConst so that they give only what ma{{.*}}
	throw &const_cast<int &>(_r); // W thrown
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: const is taken away here from what '_r' refers to, which its callers may give as const; declare '_r' DMibCastsAwayConst so that they give only what ma{{.*}}
}
