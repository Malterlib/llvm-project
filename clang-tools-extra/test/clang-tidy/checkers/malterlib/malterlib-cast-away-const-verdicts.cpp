// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// PROPOSAL §2.2 "Verdict at the root", per removed level: each row accepted
// (C) and reported (W).
#include "malterlib-cast-away-const.h"

struct CPart { int m_Value = 0; };
struct CWhole
{
	CPart m_Part;
	int const m_Const = 0;
	int *m_pMutable = nullptr;
	int const *m_pConst = nullptr;
	DMibCastsAwayConst int const *m_pDeclared = nullptr;
	int const &m_rConst = gc_Int;
	DMibCastsAwayConst int const &m_rDeclared = gc_Int; // W its initializer is a const object
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: const is taken away here from 'gc_Int', which is declared const, so changing it through what is made here is undefined; declare it without const, or k{{.*}}
	DMibCastsAwayConst umint m_Bits = 0;
	umint m_PlainBits = 0;

	// A place the function holds without const: a member of *this in a
	// non-const member function, a part of it.
	void f_Own() { const_cast<CPart &>(static_cast<CPart const &>(m_Part)).m_Value = 1; } // C
	void f_OwnConst() const { const_cast<CPart &>(m_Part).m_Value = 1; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: const is taken away here from the object 'f_OwnConst' is called on, which its callers may have as const; declare the member that changes mutable, or '{{.*}}
	// `this` of a const member function declared so.
	DMibCastsAwayConst void f_Declared() const { const_cast<CPart &>(m_Part).m_Value = 1; } // C
	// Also in a local's initializer.
	DMibCastsAwayConst void f_DeclaredLocal() const { int *p = &const_cast<CPart &>(m_Part).m_Value; *p = 1; } // C
	void f_UndeclaredLocal() const { int *p = &const_cast<CPart &>(m_Part).m_Value; *p = 1; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: const is taken away here from the object 'f_UndeclaredLocal' is called on, which its callers may have as const; declare the member that changes mutabl{{.*}}
	// An object declared const, reported whatever is annotated.
	DMibCastsAwayConst void f_ConstMember() const { const_cast<int &>(m_Const) = 1; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: const is taken away here from 'm_Const', which is declared const, so changing it through what is made here is undefined; declare it without const, or {{.*}}
	void f_ConstMemberOwn() { const_cast<int &>(m_Const) = 1; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: const is taken away here from 'm_Const', which is declared const, so changing it through what is made here is undefined; declare it without const, or {{.*}}
	// Pointer and reference members, declared so or not, and an integer one.
	void f_Members()
	{
		*const_cast<int *>(static_cast<int const *>(m_pMutable)) = 1; // C *p of a pointer to non-const
		*const_cast<int *>(m_pConst) = 1; // W
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: const is taken away here from what 'm_pConst' points to, which it may have been given as const; take the const away where it is given its value, or de{{.*}}
		*const_cast<int *>(m_pDeclared) = 1; // C
		const_cast<int &>(m_rConst) = 1; // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from what 'm_rConst' refers to, which it may have been given as const; take the const away where it is given its value, or de{{.*}}
		const_cast<int &>(m_rDeclared) = 1; // C
		*reinterpret_cast<int *>(m_Bits) = 1; // C
		*reinterpret_cast<int *>(m_PlainBits) = 1; // W
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: a pointer to non-const is made here from 'm_PlainBits', an integer that isn't declared to hold one (DMibCastsAwayConst), so what it points to may be c{{.*}}
	}
};

// Parameters: non-const reference and pointer to non-const (places),
// declared so, by value.
void fg_Parameters(int &_r, int *_p, DMibCastsAwayConst int const &_rDeclared, int const &_rPlain, int const _Value, int _Own)
{
	const_cast<int &>(static_cast<int const &>(_r)) = 1; // C
	*const_cast<int *>(static_cast<int const *>(_p)) = 1; // C
	const_cast<int &>(_rDeclared) = 1; // C
	const_cast<int &>(_rPlain) = 1; // W
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: const is taken away here from what '_rPlain' refers to, which its callers may give as const; declare '_rPlain' DMibCastsAwayConst so that they give on{{.*}}
	const_cast<int &>(_Value) = 1; // W a by-value parameter declared const
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: const is taken away here from '_Value', which is declared const, so changing it through what is made here is undefined; declare it without const, or k{{.*}}
	const_cast<int &>(static_cast<int const &>(_Own)) = 1; // C
}

// Locals: a non-const local, a const one, a constexpr one; a reference or a
// const pointer declared so, a const integer declared so.
void fg_Locals(int const *_p)
{
	int Local = 0;
	const_cast<int &>(static_cast<int const &>(Local)) = 1; // C
	int const ConstLocal = 0;
	const_cast<int &>(ConstLocal) = 1; // W
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: const is taken away here from 'ConstLocal', which is declared const, so changing it through what is made here is undefined; declare it without const, {{.*}}
	constexpr int ConstexprLocal = 0;
	(void)&const_cast<int &>(ConstexprLocal); // C discarded: consumed
	const_cast<int &>(ConstexprLocal) = 1; // W
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: const is taken away here from 'ConstexprLocal', which is declared const, so changing it through what is made here is undefined; declare it without con{{.*}}
	DMibCastsAwayConst int const *const pDeclared = _p; // W its initializer is judged: an unannotated parameter
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: const is taken away here from what '_p' points to, which its callers may give as const; declare '_p' DMibCastsAwayConst so that they give only what ma{{.*}}
	*const_cast<int *>(pDeclared) = 1; // C
	DMibCastsAwayConst int const &rDeclared = Local; // C its initializer: a non-const local
	const_cast<int &>(rDeclared) = 1; // C
	DMibCastsAwayConst umint const Bits = (umint)&Local; // C
	*reinterpret_cast<int *>(Bits) = 1; // C
	umint const PlainBits = (umint)&Local;
	*reinterpret_cast<int *>(PlainBits) = 1; // W an integer local doesn't peel
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: a pointer to non-const is made here from 'PlainBits', an integer that isn't declared to hold one (DMibCastsAwayConst), so what it points to may be con{{.*}}
}

// Variables at namespace scope.
DMibCastsAwayConst inline int const *g_pDeclared = &g_Int;
inline int const *g_pPlain = &g_Int;
inline int const gc_Array[2] = {};
void fg_Variables()
{
	*const_cast<int *>(g_pDeclared) = 1; // C
	*const_cast<int *>(g_pPlain) = 1; // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from what 'g_pPlain' points to, which it may have been given as const; take the const away where it is given its value, or de{{.*}}
	const_cast<int &>(static_cast<int const &>(g_Int)) = 1; // C a non-const variable (STOP 2: read as a place)
	const_cast<int &>(gc_Int) = 1; // W
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: const is taken away here from 'gc_Int', which is declared const, so changing it through what is made here is undefined; declare it without const, or k{{.*}}
	const_cast<int &>(gc_Constexpr) = 1; // W
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: const is taken away here from 'gc_Constexpr', which is declared const, so changing it through what is made here is undefined; declare it without const{{.*}}
	const_cast<int &>(gc_Array[1]) = 1; // W a part of a const object
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: const is taken away here from 'gc_Array', which is declared const, so changing it through what is made here is undefined; declare it without const, or{{.*}}
	const_cast<int &>(gc_Entry.m_Value) = 1; // W
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: const is taken away here from 'gc_Entry', which is declared const, so changing it through what is made here is undefined; declare it without const, or{{.*}}
}

// String literals and const temporaries.
void fg_Literals()
{
	const_cast<char *>("abc")[0] = 'x'; // W
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: const is taken away here from a string literal, which can't be changed; copy it into an array first{{.*}}
	(char &)"abc"[1] = 'y'; // W
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: const is taken away here from a string literal, which can't be changed; copy it into an array first{{.*}}
	const_cast<int &>(static_cast<int const &>(5)) = 1; // W
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: const is taken away here from a temporary made const for a reference to const, which can't be changed; give a variable{{.*}}
	const_cast<CPart &>(static_cast<CPart const &>(CPart())).m_Value = 1; // W
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: const is taken away here from a temporary made const for a reference to const, which can't be changed; give a variable{{.*}}
}

// A call's result: declared a part (DMibReturnsPart) or not.
int const &fg_Plain();
DMibReturnsPart() int const *fg_Element(DMibReturnsPart() int const *_pArray);
void fg_Results(int *_pMutable, int const *_pConst)
{
	const_cast<int &>(fg_Plain()) = 1; // W
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: const is taken away here from what 'fg_Plain' returns, which isn't declared to be a part of what it is given (DMibReturnsPart), so what it is can't be{{.*}}
	*const_cast<int *>(fg_Element(_pMutable)) = 1; // C
	*const_cast<int *>(fg_Element(_pConst)) = 1; // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from what '_pConst' points to, which its callers may give as const; declare '_pConst' DMibCastsAwayConst so that they give on{{.*}}
}
DMibCastsAwayConst umint fg_Bits();
umint fg_PlainBits();
void fg_IntegerResults()
{
	*reinterpret_cast<int *>(fg_Bits()) = 1; // C a function result declared so
	*reinterpret_cast<int *>(fg_PlainBits()) = 1; // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: a pointer to non-const is made here from 'fg_PlainBits', an integer that isn't declared to hold one (DMibCastsAwayConst), so what it points to may be {{.*}}
}

// Level k >= 2: only through a declaration declared so; a place justifies
// level 1 only.
void fg_Levels(DMibCastsAwayConst int const *const *_ppDeclared, int const *const *_ppPlain, int **_ppMutable)
{
	**const_cast<int **>(_ppDeclared) = 1; // C both levels covered by its type
	**const_cast<int **>(_ppPlain) = 1; // W
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: const is taken away here from what '_ppPlain' points to, which its callers may give as const; declare '_ppPlain' DMibCastsAwayConst so that they give {{.*}}
	int const *const *ppLocal = _ppMutable;
	(void)ppLocal;
	**const_cast<int **>(static_cast<int const *const *>(_ppMutable)) = 1; // W level 2 of a place isn't justified
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: const is taken away here from what '_ppMutable' points to, which its callers may give as const; declare '_ppMutable' DMibCastsAwayConst so that they g{{.*}}
	(void)*const_cast<int *const *>(static_cast<int const *const *>(_ppMutable)); // C discarded
	**const_cast<int **>(static_cast<int const *const *>(&g_pDeclared)) = 1; // C level 1 a place, level 2 its pointer declared so
	**const_cast<int **>(static_cast<int const *const *>(&g_pPlain)) = 1; // W
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: const is taken away here from what 'g_pPlain' points to, which it may have been given as const; take the const away where it is given its value, or de{{.*}}
}
