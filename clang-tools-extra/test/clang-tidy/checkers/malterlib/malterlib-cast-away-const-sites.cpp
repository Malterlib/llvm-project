// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// PROPOSAL §2.2 "Sites": each kind of site reported (W) and accepted (C).
#include "malterlib-cast-away-const.h"

struct CNode { CEntry const *m_pEntry; };
struct CMutableNode { CEntry *m_pEntry; };
struct CPair { int const *m_pFirst; int *m_pSecond; };
using TEntryPointer = CEntry *;
using TEntryReference = CEntry &;

// Site 1: const_cast, C-style and functional casts, at every level.
void fg_Site1(CEntry const *_p, CEntry const *const *_pp, CEntry *const *_pc, CEntry const &_r)
{
	const_cast<CEntry *>(_p)->m_Value = 1; // W const_cast, level 1
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: const is taken away here from what '_p' points to, which its callers may give as const; declare '_p' DMibCastsAwayConst so that they give only what ma{{.*}}
	((CEntry *)_p)->m_Value = 1; // W C-style
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from what '_p' points to, which its callers may give as const; declare '_p' DMibCastsAwayConst so that they give only what ma{{.*}}
	TEntryPointer(_p)->m_Value = 1; // W functional
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: const is taken away here from what '_p' points to, which its callers may give as const; declare '_p' DMibCastsAwayConst so that they give only what ma{{.*}}
	TEntryReference(_r).m_Value = 1; // W functional to a reference
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: const is taken away here from what '_r' refers to, which its callers may give as const; declare '_r' DMibCastsAwayConst so that they give only what ma{{.*}}
	(CEntry &)_r = CEntry(); // W C-style to a reference
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: const is taken away here from what '_r' refers to, which its callers may give as const; declare '_r' DMibCastsAwayConst so that they give only what ma{{.*}}
	*const_cast<CEntry **>(_pc) = &g_Entry; // W level 1 of a pointer to a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from what '_pc' points to, which its callers may give as const; declare '_pc' DMibCastsAwayConst so that they give only what {{.*}}
	(*const_cast<CEntry **>(_pp))->m_Value = 1; // W levels 1 and 2
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: const is taken away here from what '_pp' points to, which its callers may give as const; declare '_pp' DMibCastsAwayConst so that they give only what {{.*}}
	((unsigned char *)_p)[0] = 1; // W the unqualified types differ (-Wcast-qual's decomposition)
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from what '_p' points to, which its callers may give as const; declare '_p' DMibCastsAwayConst so that they give only what ma{{.*}}
	const_cast<CEntry const **>(_pc)[0] = &gc_Entry; // W a cv-variant takes level 1
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: const is added here below a level that isn't const, through which a pointer to const can be stored where a pointer to non-const is read back; make the{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:2: warning: const is taken away here from what '_pc' points to, which its callers may give as const; declare '_pc' DMibCastsAwayConst so that they give only what {{.*}}
}
void fg_Site1Accepted(CEntry *_p, CEntry const *_pc)
{
	const_cast<CEntry const *>(_p)->m_Value; // C adds const
	(void)(CEntry const *)_p; // C adds const
	(void)(CEntry const volatile *)_pc; // C adds volatile only
	CEntry volatile *pVolatile = nullptr;
	(void)const_cast<CEntry *>(pVolatile); // C takes volatile only
}

// Site 2: a call of a cast helper (DMibReturnsPart() and a result without
// its const).
struct CHelperUser
{
	void f_Write(CEntry const &_r) { fg_RemoveQualifiers(_r).m_Value = 1; } // W the helper's operand is an unannotated parameter
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: const is taken away here from what '_r' refers to, which its callers may give as const; declare '_r' DMibCastsAwayConst so that they give only what ma{{.*}}
	void f_Own() { fg_RemoveQualifiers(m_Entry).m_Value = 1; } // C its own member, non-const
	void f_Const() const { fg_RemoveQualifiers(m_Entry).m_Value = 1; } // W `this` of a const member function
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: const is taken away here from the object 'f_Const' is called on, which its callers may have as const; declare the member that changes mutable, or 'f_C{{.*}}
	int f_Read(CEntry const &_r) { return fg_RemoveQualifiers(_r).m_Value; } // C read: consumed
	CEntry m_Entry;
};

// A cast helper's result is its parameter's object without its const and
// nothing else (CONTRACTS.md §2.12): a result that is another object, or
// that takes a deeper const away too, makes no helper; its own cast is then
// a site in its body, and its calls are calls.
struct CIt { CEntry const *m_pEntry; };
CEntry &fg_DerefIt(DMibReturnsPart() CIt const &_It) { return const_cast<CEntry &>(*_It.m_pEntry); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: const is taken away here from what 'm_pEntry' points to, which it may have been given as const; take the const away where it is given its value, or de{{.*}}
CEntry *&fg_Deep(DMibReturnsPart() CEntry const *const &_p) { return const_cast<CEntry *&>(_p); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: const is taken away here from what '_p' refers to, which its callers may give as const; declare '_p' DMibCastsAwayConst so that they give only what ma{{.*}}
CEntry const *&fg_Shallow(DMibReturnsPart() CEntry const *const &_p) { return const_cast<CEntry const *&>(_p); } // C
CEntry *fg_PointerHelper(DMibReturnsPart() CEntry const *_p) { return const_cast<CEntry *>(_p); } // C
CEntry &&fg_Rvalue(DMibReturnsPart() CEntry const &_r) { return const_cast<CEntry &&>(_r); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: const is taken away here from what '_r' refers to, which its callers may give as const; declare '_r' DMibCastsAwayConst so that they give only what ma{{.*}}
void fg_NarrowUse(CIt const &_It, CEntry const *const &_p, CEntry const *_pc, CEntry const &_r)
{
	fg_DerefIt(_It).m_Value = 1; // C
	fg_Deep(_p) = nullptr; // C
	fg_Shallow(_p) = nullptr; // W
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: const is taken away here from what '_p' refers to, which its callers may give as const; declare '_p' DMibCastsAwayConst so that they give only what ma{{.*}}
	fg_PointerHelper(_pc)->m_Value = 1; // W
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: const is taken away here from what '_pc' points to, which its callers may give as const; declare '_pc' DMibCastsAwayConst so that they give only what {{.*}}
	CEntry &&rMoved = fg_Rvalue(_r); rMoved.m_Value = 1; // C
}

// Site 3: a pointer made from an integer.
void fg_Site3(umint _Bits, CEntry const *_pConst, CEntry *_p)
{
	reinterpret_cast<CEntry *>(_Bits)->m_Value = 1; // W an unannotated integer parameter
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: a pointer to non-const is made here from '_Bits', an integer that isn't declared to hold one (DMibCastsAwayConst), so what it points to may be const; {{.*}}
	((CEntry *)((umint)_pConst & ~umint(1)))->m_Value = 1; // W peels to a pointer to const
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from what '_pConst' points to, which its callers may give as const; declare '_pConst' DMibCastsAwayConst so that they give on{{.*}}
	((CEntry *)((umint)_p & ~umint(1)))->m_Value = 1; // C peels to a pointer to non-const
	(void)reinterpret_cast<CEntry const *>(_Bits); // C a pointer to const
	((CEntry *)0x1000)->m_Value = 1; // C a constant (STOP 3: read as no removal)
}
void fg_Site3Declared(DMibCastsAwayConst umint _Bits)
{
	reinterpret_cast<CEntry *>(_Bits)->m_Value = 1; // C declared to hold one
}

// Site 4: a bit cast from a type that holds a pointer to const.
void fg_Site4(CEntry const *_p, CEntry *_pMutable, umint _Bits)
{
	__builtin_bit_cast(CEntry *, _p)->m_Value = 1; // W
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: the bytes of a pointer to const are copied here into a pointer, a pointer to non-const; copy into a pointer to const{{.*}}
	std::bit_cast<CEntry *>(_p)->m_Value = 1; // W
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: the bytes of a pointer to const are copied here into a pointer, a pointer to non-const; copy into a pointer to const{{.*}}
	__builtin_bit_cast(CEntry *, _pMutable)->m_Value = 1; // C
	(void)__builtin_bit_cast(CEntry const *, _p); // C
	__builtin_bit_cast(CEntry *, _Bits)->m_Value = 1; // W an integer that isn't declared so
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: a pointer to non-const is made here from '_Bits', an integer that isn't declared to hold one (DMibCastsAwayConst), so what it points to may be const; {{.*}}
}

// Site 5: a typed memcpy of a pointer to const into a pointer to non-const.
void fg_Site5(CEntry const *_p, CNode const &_Node)
{
	CEntry *pTarget = nullptr;
	memcpy(&pTarget, &_p, sizeof(pTarget)); // W
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: the bytes of a pointer to const are copied here into a pointer, a pointer to non-const; copy into a pointer to const{{.*}}
	CEntry const *pConstTarget = nullptr;
	memcpy(&pConstTarget, &_p, sizeof(pConstTarget)); // C into a pointer to const
	CMutableNode Node;
	memcpy(&Node, &_Node, sizeof(Node)); // W a record holding a pointer to const into one holding one to non-const
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: the bytes of a pointer to const are copied here into a pointer, a pointer to non-const; copy into a pointer to const{{.*}}
	unsigned char Bytes[sizeof(_p)];
	memcpy(Bytes, &_p, sizeof(_p)); // C bytes: a stated limit
}

// Site 6: a pointer to const given to C `...` without a format attribute.
void fg_Site6(CEntry const *_p, char const *_pName, CEntry *_pMutable)
{
	fcntl(0, 1, _p); // W
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: a pointer to const is given here to the C variable arguments of 'fcntl', which read it back without const; give a pointer to non-const, or declare a p{{.*}}
	fcntl(0, 1, _pMutable); // C a pointer to non-const
	printf("%s", _pName); // C a format attribute
}

// Site 7: a union of a pointer to const with another member.
union UPun
{
	CEntry const *m_pConst; // W
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'm_pConst' holds a pointer to const in a union with 'm_pMutable', through which it is read back without const; take the union apart, or give both memb{{.*}}
	CEntry *m_pMutable;
};
union UInteger
{
	int const *m_pConst; // W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'm_pConst' holds a pointer to const in a union with 'm_Bits', through which it is read back without const; take the union apart, or give both members {{.*}}
	umint m_Bits;
};
union USame
{
	int const *m_pFirst; // C the same type
	int const *m_pSecond;
};
union UMoreConst
{
	int *m_pMutable;
	int const *m_pConst; // W another member has less const
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'm_pConst' holds a pointer to const in a union with 'm_pMutable', through which it is read back without const; take the union apart, or give both memb{{.*}}
};
union UNested
{
	CPair m_Pair; // W holds one in a member
// CHECK-MESSAGES: :[[@LINE-1]]:8: warning: 'm_Pair' holds a pointer to const in a union with 'm_Entry', through which it is read back without const; take the union apart, or give both members t{{.*}}
	CEntry m_Entry;
};

// An argument of a parameter declared so, and the object of a const member
// function declared so (2.3.1).
void fg_Change(DMibCastsAwayConst CEntry const &_r);
struct CLazy
{
	DMibCastsAwayConst void f_Fill() const;
	int m_Value = 0;
};
void fg_Calls(CEntry const &_r, CLazy const &_Lazy)
{
	CEntry Local;
	fg_Change(Local); // C
	fg_Change(_r); // W
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: '_r' of 'fg_Change' is declared DMibCastsAwayConst, so what is given to it may be changed, but here it is given what '_r' refers to, which 'fg_Calls' {{.*}}
	fg_Change(gc_Entry); // W a const object
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: '_r' of 'fg_Change' is declared DMibCastsAwayConst, so what is given to it may be changed, but here it is given 'gc_Entry', which is declared const{{.*}}
	fg_Change(CEntry()); // W a temporary made const
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: '_r' of 'fg_Change' is declared DMibCastsAwayConst, so what is given to it may be changed, but here it is given a temporary made const{{.*}}
	CLazy Lazy;
	Lazy.f_Fill(); // C
	_Lazy.f_Fill(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: 'f_Fill' is declared DMibCastsAwayConst, so the object it is called on may be changed, but here it is called on what '_Lazy' refers to, which 'fg_Call{{.*}}
	CLazy const ConstLazy;
	ConstLazy.f_Fill(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: 'f_Fill' is declared DMibCastsAwayConst, so the object it is called on may be changed, but here it is called on 'ConstLazy', which is declared const{{.*}}
}

// A store into a declaration declared so (2.3.4).
struct CHolder
{
	DMibCastsAwayConst CEntry const *m_pEntry = &g_Entry; // C
	DMibCastsAwayConst CEntry const *m_pOther = &gc_Entry; // W
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: const is taken away here from 'gc_Entry', which is declared const, so changing it through what is made here is undefined; declare it without const, or{{.*}}
	CHolder(CEntry const *_p) : m_pEntry(_p) {} // W
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: const is taken away here from what '_p' points to, which its callers may give as const; declare '_p' DMibCastsAwayConst so that they give only what ma{{.*}}
	CHolder(CEntry *_p, int) : m_pEntry(_p) {} // C
	void f_Set(CEntry const &_r) { m_pEntry = &_r; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: const is taken away here from what '_r' refers to, which its callers may give as const; declare '_r' DMibCastsAwayConst so that they give only what ma{{.*}}
	void f_SetOwn() { m_pEntry = &m_Own; } // C
	void f_Step() { ++m_pEntry; m_pEntry += 1; } // C itself
	CEntry m_Own;
};
DMibCastsAwayConst umint fg_Bits(CEntry const *_p) { return (umint)_p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: const is taken away here from what '_p' points to, which its callers may give as const; declare '_p' DMibCastsAwayConst so that they give only what ma{{.*}}
DMibCastsAwayConst umint fg_BitsOwn(CEntry *_p) { return (umint)_p; } // C
DMibCastsAwayConst umint fg_BitsNull() { return 0; } // C a constant
using TEntryConstPointer = CEntry const *;
void fg_SameType(TEntryConstPointer const *_pSource)
{
	CEntry const *pTarget = nullptr;
	memcpy(&pTarget, _pSource, sizeof(pTarget)); // C the same type, spelled otherwise
}
