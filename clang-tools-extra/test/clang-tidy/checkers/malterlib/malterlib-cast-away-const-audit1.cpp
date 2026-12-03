// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// The first audit's findings (reviews/audit-cast-away-1, CONTRACTS §2.12
// "After the first audit of the check"), each reported and accepted.
#include "malterlib-cast-away-const.h"

void fg_TakeBits(DMibCastsAwayConst umint _Bits);
void fg_ChangePointer(DMibCastsAwayConst int const *_p);
void fg_ChangeLevels(DMibCastsAwayConst int const *const *_pp);
struct CObject { int m_Value = 0; DMibCastsAwayConst void f_Fill() const; };
inline umint g_Bits = 0;

// Cause A1: the integer route and the pointer peeling are one walk: a site's
// result to an integer and back peels on to the site's operand.
void fg_A1(int const *_p, DMibCastsAwayConst int const *_pDeclared)
{
	*(int *)(umint)const_cast<int *>(&gc_Int) = 1; // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from 'gc_Int', which is declared const, so changing it through what is made here is undefined; declare it without const, or k{{.*}}
	*(int *)((umint)(int *)_p | 0) = 1; // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from what '_p' points to, which its callers may give as const; declare '_p' DMibCastsAwayConst so that they give only what ma{{.*}}
	*reinterpret_cast<int *>(reinterpret_cast<umint>(const_cast<int *>(_p)) & ~umint(3)) = 1; // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from what '_p' points to, which its callers may give as const; declare '_p' DMibCastsAwayConst so that they give only what ma{{.*}}
	fg_TakeBits((umint)const_cast<int *>(&gc_Int)); // W
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: '_Bits' of 'fg_TakeBits' is declared DMibCastsAwayConst, so what is given to it may be changed, but here it is given 'gc_Int', which is declared const{{.*}}
	*(int *)(umint)const_cast<int *>(_pDeclared) = 1; // C declared so
	int Local = 0;
	*(int *)(umint)const_cast<int *>(static_cast<int const *>(&Local)) = 1; // C its own
	umint Bits = (umint)const_cast<int *>(_p); // C converted to an integer: judged where it comes back
	*(int *)Bits = 1; // W an integer local that doesn't peel
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: a pointer to non-const is made here from 'Bits', an integer that isn't declared to hold one (DMibCastsAwayConst), so what it points to may be const; d{{.*}}
}
struct CA1
{
	void f_Store(int const *_p) { m_Bits = (umint)const_cast<int *>(_p); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: const is taken away here from what '_p' points to, which its callers may give as const; declare '_p' DMibCastsAwayConst so that they give only what ma{{.*}}
	void f_Own(int *_p) { m_Bits = (umint)const_cast<int *>(static_cast<int const *>(_p)); } // C
	DMibCastsAwayConst umint m_Bits = 0;
};
DMibCastsAwayConst umint fg_A1Return(bool _bFlag) { return _bFlag ? 0 : (umint)const_cast<int *>(&gc_Int); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: const is taken away here from 'gc_Int', which is declared const, so changing it through what is made here is undefined; declare it without const, or k{{.*}}

// Cause A2: a pointer made from an integer and made const explicitly is
// judged at the integer's root, not as a place.
void fg_A2()
{
	umint Bits = g_Bits;
	fg_ChangePointer((int const *)(int *)Bits); // W
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: '_p' of 'fg_ChangePointer' is declared DMibCastsAwayConst, so what is given to it may be changed, but here it is given 'Bits', an integer that isn't d{{.*}}
	fg_ChangePointer(static_cast<int const *>(std::bit_cast<int *>(Bits))); // W
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: '_p' of 'fg_ChangePointer' is declared DMibCastsAwayConst, so what is given to it may be changed, but here it is given 'Bits', an integer that isn't d{{.*}}
	fg_ChangePointer((int const *)__builtin_bit_cast(int *, Bits)); // W
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: '_p' of 'fg_ChangePointer' is declared DMibCastsAwayConst, so what is given to it may be changed, but here it is given 'Bits', an integer that isn't d{{.*}}
	((CObject const *)(CObject *)g_Bits)->f_Fill(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: 'f_Fill' is declared DMibCastsAwayConst, so the object it is called on may be changed, but here it is called on 'g_Bits', an integer that isn't declar{{.*}}
	int Local = 0;
	fg_ChangePointer((int const *)(int *)(umint)&Local); // C its own
	DMibCastsAwayConst int const *const pStored = (int const *)(int *)Bits; // W
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: a pointer to non-const is made here from 'Bits', an integer that isn't declared to hold one (DMibCastsAwayConst), so what it points to may be const; d{{.*}}
	(void)pStored;
}

// Cause B: a compound assignment into an integer declared so is a store.
struct CB
{
	void f_Or() { m_Bits |= (umint)&gc_Int; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: a pointer to non-const is made here from an integer made from more than one pointer, so what it points to can't be told; make it from one pointer, or {{.*}}
	void f_Difference() { m_Bits += (umint)&gc_Int - m_Bits; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: a pointer to non-const is made here from an integer made from more than one pointer, so what it points to can't be told; make it from one pointer, or {{.*}}
	void f_Tag() { m_Bits |= 1; } // C a constant
	void f_Own(int *_p) { m_Bits |= (umint)_p; } // W the declared integer and a pointer: two pointer operands (STOP 1)
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: a pointer to non-const is made here from an integer made from more than one pointer, so what it points to can't be told; make it from one pointer, or {{.*}}
	void f_Variable(umint _Tag) { m_Bits |= _Tag; } // C judged by the declared integer (STOP 1)
	void f_Merge(CEntry *_p) { m_Bits = (m_Bits & 1) | (umint)_p; } // C the old tag is a tag (STOP 2)
	void f_MergeConst(CEntry const *_p) { m_Bits = (m_Bits & 1) | (umint)_p; } // W judged by the new pointer
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: const is taken away here from what '_p' points to, which its callers may give as const; declare '_p' DMibCastsAwayConst so that they give only what ma{{.*}}
	DMibCastsAwayConst umint m_Bits = 0;
};

// Cause C: a parenthesized aggregate initialization is a store.
struct CC { DMibCastsAwayConst int const *m_p; };
struct CCDerived : CEntry { DMibCastsAwayConst int const *m_p; };
void fg_C()
{
	CC Paren(&gc_Int); // W
// CHECK-MESSAGES: :[[@LINE-1]]:11: warning: const is taken away here from 'gc_Int', which is declared const, so changing it through what is made here is undefined; declare it without const, or k{{.*}}
	CC *pNew = new CC(&gc_Int); // W
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: const is taken away here from 'gc_Int', which is declared const, so changing it through what is made here is undefined; declare it without const, or k{{.*}}
	CC Own(&g_Int); // C
	CCDerived Derived(CEntry(), &gc_Int); // W the base's initializer first
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: const is taken away here from 'gc_Int', which is declared const, so changing it through what is made here is undefined; declare it without const, or k{{.*}}
	delete pNew;
	(void)Paren, (void)Own, (void)Derived;
}

// Cause D: a destination through a conditional's arm or a comma's right side
// is a store, judged.
struct CD
{
	void f_Conditional(bool _bFlag, umint &_Other) { (_bFlag ? m_Bits : _Other) = (umint)&gc_Int; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: const is taken away here from 'gc_Int', which is declared const, so changing it through what is made here is undefined; declare it without const, or k{{.*}}
	void f_Comma() { (m_Other = 0, m_p) = &gc_Int; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: const is taken away here from 'gc_Int', which is declared const, so changing it through what is made here is undefined; declare it without const, or k{{.*}}
	void f_Own() { (m_Other = 0, m_p) = &g_Int; } // C
	DMibCastsAwayConst umint m_Bits = 0;
	DMibCastsAwayConst int const *m_p = nullptr;
	int m_Other = 0;
};

// Cause E: a reference to const bound to a pointer local writes it (it can
// be cast back).
void fg_E()
{
	int Local = 0;
	int const *p = &Local;
	int const *const &r = p;
	const_cast<int const *&>(r) = &gc_Int;
	*const_cast<int *>(p) = 1; // W p is no longer written only by its initializer
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from what 'p' points to, which it may have been given as const; take the const away where it is given its value, or declare '{{.*}}
	int const *q = &Local;
	*const_cast<int *>(q) = 1; // C only read
}

// Cause G: a depth cut-off is reported (the root is unknown).
void fg_G()
{
	int Local = 0;
	*const_cast<int *>((int const *)(int *)(int const *)(int *)(int const *)(int *)(int const *)(int *)(int const *)(int *)(int const *)(int *)(int const *)(int *)(int const *)(int *)(int const *)(int *)(int const *)(int *)(int const *)(int *)(int const *)(int *)(int const *)(int *)(int const *)(int *)(int const *)(int *)(int const *)(int *)(int const *)(int *)(int const *)(int *)(int const *)(int *)(int const *)(int *)(int const *)(int *)(int const *)(int *)(int const *)(int *)(int const *)(int *)(int const *)(int *)(int const *)(int *)(int const *)(int *)(int const *)(int *)(int const *)(int *)(int const *)(int *)(int const *)(int *)(int const *)(int *)(int const *)(int *)(int const *)(int *)(int const *)(int *)(int const *)(int *)&Local) = 1; // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from what can't be told to allow it; take the const away where what is changed is held without const, or keep the const{{.*}}
	*const_cast<int *>((int const *)(int *)(int const *)(int *)&Local) = 1; // C
}

// Levels at a call are those the caller holds const (the audit's R8c).
void fg_Levels(int **_pp, int const *const *_ppConst)
{
	int *p = &g_Int;
	fg_ChangeLevels(&p); // C no const to take away
	fg_ChangeLevels(_pp); // C
	int const *pConst = &gc_Int;
	fg_ChangeLevels(&pConst); // W level two
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: '_pp' of 'fg_ChangeLevels' is declared DMibCastsAwayConst, so what is given to it may be changed, but here it is given what 'pConst' points to, which {{.*}}
	fg_ChangeLevels(_ppConst); // W
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: '_pp' of 'fg_ChangeLevels' is declared DMibCastsAwayConst, so what is given to it may be changed, but here it is given what '_ppConst' points to, whic{{.*}}
}

// Decision 3c made exact: one narrow integer, not arithmetic on narrow ones.
void fg_Narrow(unsigned _Hi, unsigned _Lo, int _FD)
{
	*(int *)(((umint)_Hi << 32) | _Lo) = 1; // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: a pointer to non-const is made here from '_Hi', an integer that isn't declared to hold one (DMibCastsAwayConst), so what it points to may be const; de{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:3: warning: a pointer to non-const is made here from '_Lo', an integer that isn't declared to hold one (DMibCastsAwayConst), so what it points to may be const; de{{.*}}
	*(int *)(umint)_FD = 1; // C
}

// The wording: level two through an unannotated pointer member names it.
struct CK7
{
	void f()
	{
		int const *const *pp = &m_q;
		**const_cast<int **>(pp) = 1; // W
// CHECK-MESSAGES: :[[@LINE-1]]:5: warning: const is taken away here from what 'm_q' points to, which it may have been given as const; take the const away where it is given its value, or declare{{.*}}
	}
	int const *m_q = nullptr;
};
