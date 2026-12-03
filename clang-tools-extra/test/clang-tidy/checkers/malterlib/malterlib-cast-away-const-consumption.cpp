// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// PROPOSAL §2.2 "Consumption", a closed list: each use that consumes the
// result (C), and a use one step away from it that doesn't (W). The operand
// is always an unannotated parameter, which is reported when not consumed.
#include "malterlib-cast-away-const.h"

struct CPair { int m_First = 0; int *m_pPointer = nullptr; int &m_rRef = g_Int; };
void fg_TakeRef(int &_Value);
void fg_TakeConstRef(int const &_Value);
void fg_TakePointer(int *_p);
void fg_TakeConstPointer(int const *_p);
void fg_TakeDeclared(DMibCastsAwayConst int const &_Value);
int fg_Value(int _Value);
CPair fg_Copy(CPair _Pair);
int const *fg_ReturnConst(int const *_p) { return const_cast<int *>(_p); } // C returned as const
int *fg_ReturnMutable(int const *_p) { return const_cast<int *>(_p); } // W returned without const
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: const is taken away here from what '_p' points to, which its callers may give as const; declare '_p' DMibCastsAwayConst so that they give only what ma{{.*}}

void fg_Loaded(int const &_r, CPair const &_Pair, int const *const *_pp)
{
	int Copy = const_cast<int &>(_r); // C loaded
	(void)Copy;
	fg_Value(const_cast<int &>(_r)); // C loaded into a by-value parameter
	int Part = const_cast<CPair &>(_Pair).m_First; // C a part by containment loaded
	(void)Part;
	fg_Copy(const_cast<CPair &>(_Pair)); // C a copy made through a reference to const
	int *pLoaded = *const_cast<int **>(_pp); // W the loaded pointer keeps level 2 without const
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: const is taken away here from what '_pp' points to, which its callers may give as const; declare '_pp' DMibCastsAwayConst so that they give only what {{.*}}
	(void)pLoaded;
	int *const *ppLevel1 = const_cast<int *const *>(_pp); // W level 2 taken away and kept
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: const is taken away here from what '_pp' points to, which its callers may give as const; declare '_pp' DMibCastsAwayConst so that they give only what {{.*}}
	(void)ppLevel1;
	int Read = **const_cast<int **>(_pp); // C level 1 loaded, then level 2 loaded
	(void)Read;
	const_cast<int &>(_r) = 1; // W stored into
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: const is taken away here from what '_r' refers to, which its callers may give as const; declare '_r' DMibCastsAwayConst so that they give only what ma{{.*}}
	++const_cast<int &>(_r); // W stepped
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: const is taken away here from what '_r' refers to, which its callers may give as const; declare '_r' DMibCastsAwayConst so that they give only what ma{{.*}}
}
void fg_Tested(int const *_p, int const &_r)
{
	if (const_cast<int *>(_p)) // C tested
		return;
	bool bSame = const_cast<int *>(_p) == nullptr; // C compared
	(void)bSame;
	bool bNot = !const_cast<int *>(_p); // C negated
	(void)bNot;
	if (const_cast<int &>(_r) == 1) // C compared after a load
		return;
	fg_TakePointer(const_cast<int *>(_p)); // W given to a pointer to non-const
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: const is taken away here from what '_p' points to, which its callers may give as const; declare '_p' DMibCastsAwayConst so that they give only what ma{{.*}}
}
void fg_MadeConst(int const *_p, int const &_r)
{
	int const *pConst = const_cast<int *>(_p); // C made const again by an initialization
	(void)pConst;
	int const &rConst = const_cast<int &>(_r); // C a reference to const
	(void)rConst;
	fg_TakeConstRef(const_cast<int &>(_r)); // C given to a reference-to-const parameter
	fg_TakeConstPointer(const_cast<int *>(_p)); // C a pointer-to-const parameter
	(void)static_cast<int const *>(const_cast<int *>(_p)); // C explicitly
	fg_TakeDeclared(const_cast<int &>(_r)); // W a parameter declared DMibCastsAwayConst
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: '_Value' of 'fg_TakeDeclared' is declared DMibCastsAwayConst, so what is given to it may be changed, but here it is given what '_r' refers to, which '{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:18: warning: const is taken away here from what '_r' refers to, which its callers may give as const; declare '_r' DMibCastsAwayConst so that they give only what ma{{.*}}
	fg_TakeRef(const_cast<int &>(_r)); // W a reference to non-const
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: const is taken away here from what '_r' refers to, which its callers may give as const; declare '_r' DMibCastsAwayConst so that they give only what ma{{.*}}
	int *pMutable = const_cast<int *>(_p); // W
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: const is taken away here from what '_p' points to, which its callers may give as const; declare '_p' DMibCastsAwayConst so that they give only what ma{{.*}}
	(void)pMutable;
}
void fg_Discarded(int const *_p, int const &_r)
{
	const_cast<int *>(_p); // C discarded
	(void)const_cast<int &>(_r); // C
	(const_cast<int *>(_p), 0); // C the comma's left side
	(0, const_cast<int &>(_r)) = 1; // W the comma's right side, stored into
// CHECK-MESSAGES: :[[@LINE-1]]:6: warning: const is taken away here from what '_r' refers to, which its callers may give as const; declare '_r' DMibCastsAwayConst so that they give only what ma{{.*}}
}
void fg_Offset(int const *_p)
{
	int Value = const_cast<int *>(_p)[1]; // C offset, then loaded
	(void)Value;
	bool bLess = const_cast<int *>(_p) + 1 < _p; // C offset, then compared
	(void)bLess;
	const_cast<int *>(_p)[1] = 1; // W offset, then stored into
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: const is taken away here from what '_p' points to, which its callers may give as const; declare '_p' DMibCastsAwayConst so that they give only what ma{{.*}}
	fg_TakePointer(const_cast<int *>(_p) + 1); // W offset, then given away
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: const is taken away here from what '_p' points to, which its callers may give as const; declare '_p' DMibCastsAwayConst so that they give only what ma{{.*}}
}
void fg_Integer(int const *_p)
{
	umint Bits = (umint)const_cast<int *>(_p); // C converted to an integer
	(void)Bits;
	umint Other = reinterpret_cast<umint>(const_cast<int *>(_p)); // C
	(void)Other;
	long Difference = const_cast<int *>(_p) - _p; // C a difference
	(void)Difference;
}
void fg_Members(CPair const &_Pair)
{
	*const_cast<CPair &>(_Pair).m_pPointer = 1; // C the pointer member is loaded (its own type)
	const_cast<CPair &>(_Pair).m_rRef = 1; // C a reference member is read
	const_cast<CPair &>(_Pair).m_First = 1; // W
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: const is taken away here from what '_Pair' refers to, which its callers may give as const; declare '_Pair' DMibCastsAwayConst so that they give only w{{.*}}
}
void fg_Conditional(bool _b, int const *_p)
{
	int Value = *(_b ? const_cast<int *>(_p) : nullptr); // C a conditional's value loaded
	(void)Value;
	*(_b ? const_cast<int *>(_p) : nullptr) = 1; // W
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: const is taken away here from what '_p' points to, which its callers may give as const; declare '_p' DMibCastsAwayConst so that they give only what ma{{.*}}
	int Statement = *({ const_cast<int *>(_p); }); // C a statement expression's value loaded
	(void)Statement;
}
void fg_Braces(int const *_p)
{
	int const *Const[] = {const_cast<int *>(_p)}; // C made const again in braces
	int *Mutable[] = {const_cast<int *>(_p)}; // W
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: const is taken away here from what '_p' points to, which its callers may give as const; declare '_p' DMibCastsAwayConst so that they give only what ma{{.*}}
	(void)Const, (void)Mutable;
}
void fg_ReadConst(int const &_Value);
void fg_AsConstUse(int const &_r)
{
	fg_ReadConst(std::as_const(const_cast<int &>(_r))); // C made const again by std::as_const (a builtin to clang)
	fg_ReadConst(const_cast<int &>(_r)); // C
}
