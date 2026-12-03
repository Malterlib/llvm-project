// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// The table-driven test of the classification (CastAwayConstClassifier):
// for every entry that is a conversion (each class of cast and each kind of
// conversion), an initialization form, a kind of call or an unevaluated
// operand, at least one reported case (W) and one accepted case (C), each
// tagged with its entry. The gate (table_gate.py) lists the entries from
// the classifier's own source and fails when one has no case here and no
// stated exemption.
#include "malterlib-cast-away-const.h"

namespace std
{
	template <class E>
	class initializer_list
	{
		E const *m_pBegin;
		unsigned long m_Size;

	public:
		constexpr initializer_list() : m_pBegin(nullptr), m_Size(0) {}
		constexpr E const *begin() const { return m_pBegin; }
	};
	class type_info;
}

using TIntPointer = int *;
void fg_TakeRef(int &_r);
bool g_bFlag2 = false;
struct CBase { virtual ~CBase(); };
struct CDer : CBase { int m_V = 0; };
struct CAgg { DMibCastsAwayConst int const *m_p; };
struct COuterAgg { CAgg m_Inner; };
struct CBitsAgg { DMibCastsAwayConst umint m_Bits; };

// ----- conversions: each class of cast ------------------------------------
void fg_Casts(int const &_c, int const *_pC, int *_pN, CBase const *_pB, int const *const *_ppC)
{
	int Local = 0;
	*(int *)&_c = 1; // W [stmt:CStyleCastExpr] [stmt:ImplicitCastExpr] [conv:KeepObject]
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from what '_c' refers to, which its callers may give as const; declare '_c' DMibCastsAwayConst so that they give only what ma{{.*}}
	*(int *)&Local = 1; // C [stmt:CStyleCastExpr] [stmt:ImplicitCastExpr] [conv:KeepObject]
	(TIntPointer(&_c))[0] = 1; // W [stmt:CXXFunctionalCastExpr]
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from what '_c' refers to, which its callers may give as const; declare '_c' DMibCastsAwayConst so that they give only what ma{{.*}}
	(TIntPointer(&Local))[0] = 1; // C [stmt:CXXFunctionalCastExpr]
	const_cast<int &>(_c) = 1; // W [stmt:CXXConstCastExpr]
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: const is taken away here from what '_c' refers to, which its callers may give as const; declare '_c' DMibCastsAwayConst so that they give only what ma{{.*}}
	const_cast<int &>(std::as_const(Local)) = 1; // C [stmt:CXXConstCastExpr]
	fg_TakeRef(static_cast<int &>(const_cast<int &>(_c))); // W [stmt:CXXStaticCastExpr]
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: const is taken away here from what '_c' refers to, which its callers may give as const; declare '_c' DMibCastsAwayConst so that they give only what ma{{.*}}
	(void)static_cast<int const &>(const_cast<int &>(_c)); // C [stmt:CXXStaticCastExpr] made const again
	*reinterpret_cast<int *>((umint)&gc_Int) = 1; // W [stmt:CXXReinterpretCastExpr] [conv:IntegerToPointer]
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from 'gc_Int', which is declared const, so changing it through what is made here is undefined; declare it without const, or k{{.*}}
	*reinterpret_cast<int *>((umint)&Local) = 1; // C [stmt:CXXReinterpretCastExpr] [conv:IntegerToPointer]
	const_cast<CDer *>(dynamic_cast<CDer const *>(_pB))->m_V = 1; // W [stmt:CXXDynamicCastExpr]
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: const is taken away here from what '_pB' points to, which its callers may give as const; declare '_pB' DMibCastsAwayConst so that they give only what {{.*}}
	CDer LocalDer;
	const_cast<CDer *>(dynamic_cast<CDer const *>(&LocalDer))->m_V = 1; // C [stmt:CXXDynamicCastExpr]
	*__builtin_bit_cast(int *, _pC) = 1; // W [stmt:BuiltinBitCastExpr] [conv:BitCastLoad]
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: the bytes of a pointer to const are copied here into a pointer, a pointer to non-const; copy into a pointer to const{{.*}}
	*__builtin_bit_cast(int *, _pN) = 1; // C [stmt:BuiltinBitCastExpr] [conv:BitCastLoad]
	int *pLevel2 = *const_cast<int **>(_ppC); // W [conv:Load] a load consumes level 1 only
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: const is taken away here from what '_ppC' points to, which its callers may give as const; declare '_ppC' DMibCastsAwayConst so that they give only wha{{.*}}
	(void)pLevel2;
	int Loaded = const_cast<int &>(_c); // C [conv:Load]
	(void)Loaded;
	*(int *)(umint)const_cast<int *>(_pC) = 1; // W [conv:PointerToInteger] the way back is judged
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from what '_pC' points to, which its callers may give as const; declare '_pC' DMibCastsAwayConst so that they give only what {{.*}}
	umint Bits = (umint)const_cast<int *>(_pC); // C [conv:PointerToInteger]
	(void)Bits;
	*(int *)(umint)(unsigned)(umint)&gc_Int = 1; // W [conv:Integral] truncated and widened back: that pointer
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from 'gc_Int', which is declared const, so changing it through what is made here is undefined; declare it without const, or k{{.*}}
	*(int *)(umint)(unsigned)(umint)_pN = 1; // C [conv:Integral]
	*const_cast<int *>(g_bFlag2 ? _pC : nullptr) = 1; // W [conv:Null]
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from what '_pC' points to, which its callers may give as const; declare '_pC' DMibCastsAwayConst so that they give only what {{.*}}
	*const_cast<int *>(g_bFlag2 ? _pN : nullptr) = 1; // C [conv:Null]
	if (int *p = const_cast<int *>(_pC)) // W [conv:ToBoolean] kept in a variable, tested after
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: const is taken away here from what '_pC' points to, which its callers may give as const; declare '_pC' DMibCastsAwayConst so that they give only what {{.*}}
		*p = 1;
	if (const_cast<int *>(_pC)) // C [conv:ToBoolean]
		;
	(void)(const_cast<int &>(_c) = 1); // W [conv:ToVoid]
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: const is taken away here from what '_c' refers to, which its callers may give as const; declare '_c' DMibCastsAwayConst so that they give only what ma{{.*}}
	(void)const_cast<int &>(_c); // C [conv:ToVoid]
	*(int *)(umint)(double)(umint)_pN = 1; // W [conv:Numeric] an integer made from a number: unknown
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: a pointer to non-const is made here from an integer, an integer that isn't declared to hold one (DMibCastsAwayConst), so what it points to may be cons{{.*}}
	*(int *)(umint)(double)0 = 1; // C [conv:Numeric] a constant
}
void fg_Decay(int const *_aC[2])
{
	int const *aC[2] = {&gc_Int, &gc_Int};
	int *aN[2];
	int *aN2[2];
	memcpy(aN, aC, sizeof(aN)); // W [conv:Decay] an array operand of memcpy
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: the bytes of a pointer to const are copied here into a pointer, a pointer to non-const; copy into a pointer to const{{.*}}
	memcpy(aN, aN2, sizeof(aN)); // C [conv:Decay]
}
struct CConvert
{
	int m_V = 0;
	DMibCastsAwayConst operator int *() const;
};
void fg_UserDefined(CConvert const &_c)
{
	CConvert Local;
	int *pW = _c; // W [conv:UserDefined] the object of a conversion function declared so
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: 'operator int *' is declared DMibCastsAwayConst, so the object it is called on may be changed, but here it is called on what '_c' refers to, which 'fg{{.*}}
	int *pC = Local; // C [conv:UserDefined]
	(void)pW, (void)pC;
}

// ----- initializations ------------------------------------------------------
struct CMemberInit
{
	DMibCastsAwayConst int const *m_p;
	CMemberInit(int const *_pC) : m_p(_pC) {} // W [init:Member]
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: const is taken away here from what '_pC' points to, which its callers may give as const; declare '_pC' DMibCastsAwayConst so that they give only what {{.*}}
	CMemberInit(int *_pN, int) : m_p(_pN) {} // C [init:Member]
};
struct CDefaultInit
{
	DMibCastsAwayConst int const *m_p = &gc_Int; // W [init:Default]
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: const is taken away here from 'gc_Int', which is declared const, so changing it through what is made here is undefined; declare it without const, or k{{.*}}
	DMibCastsAwayConst int const *m_q = &g_Int; // C [init:Default]
};
DMibCastsAwayConst umint fg_ReturnBits(int const *_pC) { return (umint)_pC; } // W [stmt:ReturnStmt]
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: const is taken away here from what '_pC' points to, which its callers may give as const; declare '_pC' DMibCastsAwayConst so that they give only what {{.*}}
DMibCastsAwayConst umint fg_ReturnBits2(int *_pN) { return (umint)_pN; } // C [stmt:ReturnStmt]
NMib::NConcurrency::TCFuture<int> fg_Coroutine(int const &_c)
{
	co_return (const_cast<int &>(_c) = 1); // W [stmt:CoreturnStmt]
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: const is taken away here from what '_c' refers to, which its callers may give as const; declare '_c' DMibCastsAwayConst so that they give only what ma{{.*}}
}
NMib::NConcurrency::TCFuture<int> fg_Coroutine2(int const &_c)
{
	co_return (int)const_cast<int &>(_c); // C [stmt:CoreturnStmt] loaded
}
struct CCopied
{
	CCopied();
	CCopied(DMibCastsAwayConst CCopied const &_Other);
};
void fg_Initializations(int const *_pC, int *_pN, CAgg &_s, CBitsAgg &_b)
{
	int Local = 0;
	DMibCastsAwayConst int const *const pV = &gc_Int; // W [init:Variable] [stmt:DeclStmt]
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: const is taken away here from 'gc_Int', which is declared const, so changing it through what is made here is undefined; declare it without const, or k{{.*}}
	DMibCastsAwayConst int const *const pV2 = &Local; // C [init:Variable] [stmt:DeclStmt]
	(void)pV, (void)pV2;
	CAgg A{&gc_Int}; // W [stmt:InitListExpr]
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: const is taken away here from 'gc_Int', which is declared const, so changing it through what is made here is undefined; declare it without const, or k{{.*}}
	CAgg B{&Local}; // C [stmt:InitListExpr]
	CAgg D{.m_p = &gc_Int}; // W [stmt:InitListExpr] designated
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: const is taken away here from 'gc_Int', which is declared const, so changing it through what is made here is undefined; declare it without const, or k{{.*}}
	CAgg E{.m_p = &Local}; // C [stmt:InitListExpr] designated
	COuterAgg O{{&gc_Int}}; // W [stmt:InitListExpr] nested
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: const is taken away here from 'gc_Int', which is declared const, so changing it through what is made here is undefined; declare it without const, or k{{.*}}
	COuterAgg O2{{&Local}}; // C [stmt:InitListExpr] nested
	CAgg Arr[1] = {{&gc_Int}}; // W [stmt:InitListExpr] an array of aggregates
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: const is taken away here from 'gc_Int', which is declared const, so changing it through what is made here is undefined; declare it without const, or k{{.*}}
	CAgg Arr2[1] = {{&Local}}; // C [stmt:InitListExpr]
	CAgg P(&gc_Int); // W [stmt:CXXParenListInitExpr]
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: const is taken away here from 'gc_Int', which is declared const, so changing it through what is made here is undefined; declare it without const, or k{{.*}}
	CAgg P2(&Local); // C [stmt:CXXParenListInitExpr]
	(void)A, (void)B, (void)D, (void)E, (void)O, (void)O2, (void)Arr, (void)Arr2, (void)P, (void)P2;
	_s.m_p = &gc_Int; // W [stmt:BinaryOperator]
// CHECK-MESSAGES: :[[@LINE-1]]:11: warning: const is taken away here from 'gc_Int', which is declared const, so changing it through what is made here is undefined; declare it without const, or k{{.*}}
	_s.m_p = &Local; // C [stmt:BinaryOperator]
	_b.m_Bits |= (umint)&gc_Int; // W [stmt:CompoundAssignOperator]
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: a pointer to non-const is made here from an integer made from more than one pointer, so what it points to can't be told; make it from one pointer, or {{.*}}
	_b.m_Bits |= 1; // C [stmt:CompoundAssignOperator]
	CAgg Literal = (CAgg){&gc_Int}; // W [stmt:CompoundLiteralExpr]
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: const is taken away here from 'gc_Int', which is declared const, so changing it through what is made here is undefined; declare it without const, or k{{.*}}
	CAgg Literal2 = (CAgg){&Local}; // C [stmt:CompoundLiteralExpr]
	(void)Literal, (void)Literal2;
	int *const &rTemporary = const_cast<int *>(_pC); // W [stmt:MaterializeTemporaryExpr] a reference to the result kept
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: const is taken away here from what '_pC' points to, which its callers may give as const; declare '_pC' DMibCastsAwayConst so that they give only what {{.*}}
	int const *const &rTemporary2 = const_cast<int *>(_pC); // C [stmt:MaterializeTemporaryExpr] made const again
	(void)rTemporary, (void)rTemporary2;
	int **ppNew = new int *(const_cast<int *>(_pC)); // W [stmt:CXXNewExpr]
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: const is taken away here from what '_pC' points to, which its callers may give as const; declare '_pC' DMibCastsAwayConst so that they give only what {{.*}}
	int *pNew = new int(*const_cast<int *>(_pC)); // C [stmt:CXXNewExpr] loaded
	(void)ppNew, (void)pNew;
	std::initializer_list<int *> List = {const_cast<int *>(_pC)}; // W [stmt:CXXStdInitializerListExpr]
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: const is taken away here from what '_pC' points to, which its callers may give as const; declare '_pC' DMibCastsAwayConst so that they give only what {{.*}}
	std::initializer_list<int> List2 = {*const_cast<int *>(_pC)}; // C [stmt:CXXStdInitializerListExpr] loaded
	(void)List, (void)List2;
	CCopied const Copies[1] = {};
	auto Capture = [Copies] {}; // W [stmt:ArrayInitLoopExpr] each const element given to the copy constructor declared so
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: '_Other' of 'CCopied' is declared DMibCastsAwayConst, so what is given to it may be changed, but here it is given 'Copies', which is declared const{{.*}}
	CCopied Copies2[1] = {};
	auto Capture2 = [Copies2] {}; // C [stmt:ArrayInitLoopExpr]
	(void)Capture, (void)Capture2;
}
void fg_Throws(int const *_pC)
{
	if (g_bFlag2)
		throw const_cast<int *>(_pC); // W [stmt:CXXThrowExpr]
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: const is taken away here from what '_pC' points to, which its callers may give as const; declare '_pC' DMibCastsAwayConst so that they give only what {{.*}}
	throw *const_cast<int *>(_pC); // C [stmt:CXXThrowExpr] loaded
}

// ----- calls ------------------------------------------------------------------
void fg_ChangeP(DMibCastsAwayConst int const *_p);
void fg_Var(int, ...);
struct CCalls
{
	void f_Change(DMibCastsAwayConst int const *_p);
	static void fs_Change(DMibCastsAwayConst int const *_p);
	CCalls &operator<<(DMibCastsAwayConst int const *_p);
	void operator()(DMibCastsAwayConst int const *_p);
	DMibCastsAwayConst void f_ConstAnn() const;
};
struct CCtor
{
	CCtor(DMibCastsAwayConst int const *_p);
	CCtor(DMibCastsAwayConst int const *_p, int);
};
struct CInherits : CCtor
{
	using CCtor::CCtor;
};
void operator""_ann(DMibCastsAwayConst char const *_p, unsigned long);
void operator""_plain(char const *_p, unsigned long);
void fg_Calls(int const *_pC, int *_pN, CCalls &_o, CCalls const &_cc)
{
	CCalls Local;
	fg_ChangeP(_pC); // W [stmt:CallExpr] [call:Function]
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: '_p' of 'fg_ChangeP' is declared DMibCastsAwayConst, so what is given to it may be changed, but here it is given what '_pC' points to, which 'fg_Calls{{.*}}
	fg_ChangeP(_pN); // C [stmt:CallExpr] [call:Function]
	_o.f_Change(_pC); // W [stmt:CXXMemberCallExpr] [call:Member]
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: '_p' of 'f_Change' is declared DMibCastsAwayConst, so what is given to it may be changed, but here it is given what '_pC' points to, which 'fg_Calls' {{.*}}
	_o.f_Change(_pN); // C [stmt:CXXMemberCallExpr] [call:Member]
	CCalls::fs_Change(_pC); // W [call:StaticMember]
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: '_p' of 'fs_Change' is declared DMibCastsAwayConst, so what is given to it may be changed, but here it is given what '_pC' points to, which 'fg_Calls'{{.*}}
	CCalls::fs_Change(_pN); // C [call:StaticMember]
	_o << _pC; // W [stmt:CXXOperatorCallExpr] [call:Operator]
// CHECK-MESSAGES: :[[@LINE-1]]:8: warning: '_p' of 'operator<<' is declared DMibCastsAwayConst, so what is given to it may be changed, but here it is given what '_pC' points to, which 'fg_Calls{{.*}}
	_o << _pN; // C [stmt:CXXOperatorCallExpr] [call:Operator]
	_o(_pC); // W [call:CallOperator]
// CHECK-MESSAGES: :[[@LINE-1]]:5: warning: '_p' of 'operator()' is declared DMibCastsAwayConst, so what is given to it may be changed, but here it is given what '_pC' points to, which 'fg_Calls{{.*}}
	_o(_pN); // C [call:CallOperator]
	auto Lambda = [](int, ...) {};
	Lambda(1, _pC); // W [call:Lambda] C variable arguments of a lambda
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: a pointer to const is given here to the C variable arguments of 'operator()', which read it back without const; give a pointer to non-const, or declar{{.*}}
	Lambda(1, _pN); // C [call:Lambda]
	void (*pVar)(int, ...) = fg_Var;
	pVar(1, _pC); // W [call:Pointer]
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: a pointer to const is given here to the C variable arguments of '', which read it back without const; give a pointer to non-const, or declare a parame{{.*}}
	pVar(1, _pN); // C [call:Pointer]
	void (&rVar)(int, ...) = fg_Var;
	rVar(1, _pC); // W [call:Reference]
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: a pointer to const is given here to the C variable arguments of '', which read it back without const; give a pointer to non-const, or declare a parame{{.*}}
	rVar(1, _pN); // C [call:Reference]
	"abc"_ann; // W [stmt:UserDefinedLiteral] a string literal
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: '_p' of 'operator""_ann' is declared DMibCastsAwayConst, so what is given to it may be changed, but here it is given a string literal{{.*}}
	"abc"_plain; // C [stmt:UserDefinedLiteral]
	CCtor Made(_pC); // W [stmt:CXXConstructExpr] [call:Constructor]
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: '_p' of 'CCtor' is declared DMibCastsAwayConst, so what is given to it may be changed, but here it is given what '_pC' points to, which 'fg_Calls' has{{.*}}
	CCtor Made2(_pN); // C [stmt:CXXConstructExpr] [call:Constructor]
	(void)CCtor(_pC, 1); // W [stmt:CXXTemporaryObjectExpr]
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: '_p' of 'CCtor' is declared DMibCastsAwayConst, so what is given to it may be changed, but here it is given what '_pC' points to, which 'fg_Calls' has{{.*}}
	(void)CCtor(_pN, 1); // C [stmt:CXXTemporaryObjectExpr]
	CInherits Inherited(_pC); // W [call:Inherited]
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: '_p' of 'CCtor' is declared DMibCastsAwayConst, so what is given to it may be changed, but here it is given what '_pC' points to, which 'fg_Calls' has{{.*}}
	CInherits Inherited2(_pN); // C [call:Inherited]
	_cc.f_ConstAnn(); // W [call:Object]
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: 'f_ConstAnn' is declared DMibCastsAwayConst, so the object it is called on may be changed, but here it is called on what '_cc' refers to, which 'fg_Ca{{.*}}
	Local.f_ConstAnn(); // C [call:Object]
	int const Constant = 0;
	fg_RemoveQualifiers(Constant) = 1; // W [call:Helper]
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: const is taken away here from 'Constant', which is declared const, so changing it through what is made here is undefined; declare it without const, or{{.*}}
	int Own = 0;
	fg_RemoveQualifiers(std::as_const(Own)) = 1; // C [call:Helper]
}
struct CCopiedHolder // W [call:Implicit] its implicit copy constructor gives the member's copy constructor declared so what it has as const
// CHECK-MESSAGES: :[[@LINE-1]]:8: warning: '_Other' of 'CCopied' is declared DMibCastsAwayConst, so what is given to it may be changed, but here it is given what the implicit 'CCopiedHolder' co{{.*}}
{
	CCopied m_Copied;
};
void fg_ImplicitCopy(CCopiedHolder const &_h)
{
	CCopiedHolder Copy = _h; // C [call:Implicit] the implicit copy constructor is reported at its class
	(void)Copy;
}
struct CCopiedHolderWritten
{
	CCopied m_Copied;
	CCopiedHolderWritten(DMibCastsAwayConst CCopiedHolderWritten const &_Other) : m_Copied(_Other.m_Copied) {} // C [call:Implicit] written out with its parameter declared so
};
struct CActorT : NMib::NConcurrency::CActor
{
	NMib::NConcurrency::TCFuture<int> f_Take(DMibCastsAwayConst int const *_p);
};
NMib::NConcurrency::TCFuture<int> fg_Actor(NMib::NConcurrency::TCActor<CActorT> _Actor)
{
	int Local = 0;
	co_await _Actor.f_Bind<&CActorT::f_Take>(&Local); // C [call:Actor]
	co_await _Actor.f_Bind<&CActorT::f_Take>(&gc_Int); // W [call:Actor]
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: '_p' of 'f_Take' is declared DMibCastsAwayConst, so what is given to it may be changed, but here it is given 'gc_Int', which is declared const{{.*}}
	co_return 0;
}

// ----- unevaluated operands -----------------------------------------------
template <auto tf_Value>
concept CAlways = true;
struct CPoly { virtual ~CPoly(); int m_V = 0; };
void fg_Unevaluated(int const *_pC, CPoly const *_pPoly)
{
	int Local = 0;
	(void)sizeof(*const_cast<int *>(_pC) = 1); // C [stmt:UnaryExprOrTypeTraitExpr]
	*const_cast<int *>(_pC) = 1; // W [stmt:UnaryExprOrTypeTraitExpr] [stmt:CXXNoexceptExpr] [stmt:RequiresExpr] [stmt:ExpressionTraitExpr] [uneval:Decltype] [uneval:TypeOfExpr] [uneval:GenericSelection] [stmt:ConceptSpecializationExpr] the same, evaluated
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from what '_pC' points to, which its callers may give as const; declare '_pC' DMibCastsAwayConst so that they give only what {{.*}}
	(void)noexcept(*const_cast<int *>(_pC) = 1); // C [stmt:CXXNoexceptExpr]
	if constexpr (requires { *const_cast<int *>(_pC) = 1; }) // C [stmt:RequiresExpr]
		;
	(void)__is_lvalue_expr(*const_cast<int *>(_pC) = 1); // C [stmt:ExpressionTraitExpr]
	decltype(*const_cast<int *>(_pC) = 1) rDecltype = Local; // C [uneval:Decltype]
	__typeof__(*const_cast<int *>(_pC) = 1) rTypeof = Local; // C [uneval:TypeOfExpr]
	(void)rDecltype, (void)rTypeof;
	(void)_Generic(*const_cast<int *>(_pC) = 1, int: 0, default: 1); // C [uneval:GenericSelection]
	static_assert(CAlways<&fg_ChangeP>); // C [stmt:ConceptSpecializationExpr] a concept-id's arguments name nothing that runs
	(void)&fg_ChangeP; // W [stmt:ConceptSpecializationExpr] the same naming, evaluated
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: a pointer to 'fg_ChangeP', which takes the const away from what it is given, can call it with what isn't verified to allow it; call it directly{{.*}}
	(void)typeid(*const_cast<CPoly *>(_pPoly)); // W [stmt:CXXTypeidExpr] a polymorphic glvalue: evaluated
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: const is taken away here from what '_pPoly' points to, which its callers may give as const; declare '_pPoly' DMibCastsAwayConst so that they give only{{.*}}
	(void)typeid(*const_cast<int *>(_pC) = 1); // C [stmt:CXXTypeidExpr] not polymorphic: unevaluated
}

// ----- types (after the fourth audit): each level kind and each wrapper of
// the type table as the pointer whose pointee loses const (type1: level one
// of the site) and as the pointer at level one of a cast that takes const away
// at level two (type2): reported where nothing allows it, accepted where the
// pointer is declared so (its levels counted through the class)
#define DAnnType [[clang::annotate_type("cast-away")]]
namespace NTypes
{
	typedef int const *TPC;
}
using NTypes::TPC;
using TTypedefPC = int const *;
template <class T>
using TAliasPtr = T *;
inline int const *g_pTypeC = nullptr;
void fg_TypeTypedef(TTypedefPC _p, DMibCastsAwayConst TTypedefPC _q, TTypedefPC *_pp, DMibCastsAwayConst TTypedefPC *_qq)
{
	*(int *)_p = 1; // W [type1:Typedef]
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from what '_p' points to, which its callers may give as const; declare '_p' DMibCastsAwayConst so that they give only what ma{{.*}}
	*(int *)_q = 1; // C [type1:Typedef]
	**(int **)_pp = 1; // W [type2:Typedef]
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: const is taken away here from what '_pp' points to, which its callers may give as const; declare '_pp' DMibCastsAwayConst so that they give only what {{.*}}
	**(int **)_qq = 1; // C [type2:Typedef]
}
void fg_TypeUsing(TPC _p, DMibCastsAwayConst TPC _q, TPC *_pp, DMibCastsAwayConst TPC *_qq)
{
	*(int *)_p = 1; // W [type1:Using]
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from what '_p' points to, which its callers may give as const; declare '_p' DMibCastsAwayConst so that they give only what ma{{.*}}
	*(int *)_q = 1; // C [type1:Using]
	**(int **)_pp = 1; // W [type2:Using]
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: const is taken away here from what '_pp' points to, which its callers may give as const; declare '_pp' DMibCastsAwayConst so that they give only what {{.*}}
	**(int **)_qq = 1; // C [type2:Using]
}
void fg_TypeAttributed(int const *DAnnType _p, DMibCastsAwayConst int const *DAnnType _q, int const *DAnnType *_pp, DMibCastsAwayConst int const *DAnnType *_qq)
{
	*(int *)_p = 1; // W [type1:Attributed]
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from what '_p' points to, which its callers may give as const; declare '_p' DMibCastsAwayConst so that they give only what ma{{.*}}
	*(int *)_q = 1; // C [type1:Attributed]
	**(int **)_pp = 1; // W [type2:Attributed]
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: const is taken away here from what '_pp' points to, which its callers may give as const; declare '_pp' DMibCastsAwayConst so that they give only what {{.*}}
	**(int **)_qq = 1; // C [type2:Attributed]
}
void fg_TypeDecltype(decltype(g_pTypeC) _p, DMibCastsAwayConst decltype(g_pTypeC) _q, decltype(g_pTypeC) *_pp, DMibCastsAwayConst decltype(g_pTypeC) *_qq)
{
	*(int *)_p = 1; // W [type1:Decltype]
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from what '_p' points to, which its callers may give as const; declare '_p' DMibCastsAwayConst so that they give only what ma{{.*}}
	*(int *)_q = 1; // C [type1:Decltype]
	**(int **)_pp = 1; // W [type2:Decltype]
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: const is taken away here from what '_pp' points to, which its callers may give as const; declare '_pp' DMibCastsAwayConst so that they give only what {{.*}}
	**(int **)_qq = 1; // C [type2:Decltype]
}
void fg_TypeTypeOfExpr(__typeof__(g_pTypeC) _p, DMibCastsAwayConst __typeof__(g_pTypeC) _q, __typeof__(g_pTypeC) *_pp, DMibCastsAwayConst __typeof__(g_pTypeC) *_qq)
{
	*(int *)_p = 1; // W [type1:TypeOfExpr]
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from what '_p' points to, which its callers may give as const; declare '_p' DMibCastsAwayConst so that they give only what ma{{.*}}
	*(int *)_q = 1; // C [type1:TypeOfExpr]
	**(int **)_pp = 1; // W [type2:TypeOfExpr]
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: const is taken away here from what '_pp' points to, which its callers may give as const; declare '_pp' DMibCastsAwayConst so that they give only what {{.*}}
	**(int **)_qq = 1; // C [type2:TypeOfExpr]
}
void fg_TypeTypeOf(__typeof__(int const *) _p, DMibCastsAwayConst __typeof__(int const *) _q, __typeof__(int const *) *_pp, DMibCastsAwayConst __typeof__(int const *) *_qq)
{
	*(int *)_p = 1; // W [type1:TypeOf]
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from what '_p' points to, which its callers may give as const; declare '_p' DMibCastsAwayConst so that they give only what ma{{.*}}
	*(int *)_q = 1; // C [type1:TypeOf]
	**(int **)_pp = 1; // W [type2:TypeOf]
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: const is taken away here from what '_pp' points to, which its callers may give as const; declare '_pp' DMibCastsAwayConst so that they give only what {{.*}}
	**(int **)_qq = 1; // C [type2:TypeOf]
}
void fg_TypeUnaryTransform(__add_pointer(int const) _p, DMibCastsAwayConst __add_pointer(int const) _q, __add_pointer(int const) *_pp, DMibCastsAwayConst __add_pointer(int const) *_qq)
{
	*(int *)_p = 1; // W [type1:UnaryTransform]
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from what '_p' points to, which its callers may give as const; declare '_p' DMibCastsAwayConst so that they give only what ma{{.*}}
	*(int *)_q = 1; // C [type1:UnaryTransform]
	**(int **)_pp = 1; // W [type2:UnaryTransform]
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: const is taken away here from what '_pp' points to, which its callers may give as const; declare '_pp' DMibCastsAwayConst so that they give only what {{.*}}
	**(int **)_qq = 1; // C [type2:UnaryTransform]
}
void fg_TypeTemplateSpecialization(TAliasPtr<int const> _p, DMibCastsAwayConst TAliasPtr<int const> _q, TAliasPtr<int const> *_pp, DMibCastsAwayConst TAliasPtr<int const> *_qq)
{
	*(int *)_p = 1; // W [type1:TemplateSpecialization]
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from what '_p' points to, which its callers may give as const; declare '_p' DMibCastsAwayConst so that they give only what ma{{.*}}
	*(int *)_q = 1; // C [type1:TemplateSpecialization]
	**(int **)_pp = 1; // W [type2:TemplateSpecialization]
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: const is taken away here from what '_pp' points to, which its callers may give as const; declare '_pp' DMibCastsAwayConst so that they give only what {{.*}}
	**(int **)_qq = 1; // C [type2:TemplateSpecialization]
}
void fg_TypeAtomic(_Atomic(int const *) _p, DMibCastsAwayConst _Atomic(int const *) _q, _Atomic(int const *) *_pp, DMibCastsAwayConst _Atomic(int const *) *_qq)
{
	*(int *)_p = 1; // W [type1:Atomic]
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from what '_p' points to, which its callers may give as const; declare '_p' DMibCastsAwayConst so that they give only what ma{{.*}}
	*(int *)_q = 1; // C [type1:Atomic]
	**(int **)_pp = 1; // W [type2:Atomic]
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: const is taken away here from what '_pp' points to, which its callers may give as const; declare '_pp' DMibCastsAwayConst so that they give only what {{.*}}
	**(int **)_qq = 1; // C [type2:Atomic]
}
void fg_TypePointer(int const * _p, DMibCastsAwayConst int const * _q, int const * *_pp, DMibCastsAwayConst int const * *_qq)
{
	*(int *)_p = 1; // W [type1:Pointer]
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from what '_p' points to, which its callers may give as const; declare '_p' DMibCastsAwayConst so that they give only what ma{{.*}}
	*(int *)_q = 1; // C [type1:Pointer]
	**(int **)_pp = 1; // W [type2:Pointer]
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: const is taken away here from what '_pp' points to, which its callers may give as const; declare '_pp' DMibCastsAwayConst so that they give only what {{.*}}
	**(int **)_qq = 1; // C [type2:Pointer]
}
void fg_AtomicAnn(DMibCastsAwayConst _Atomic(int const *) _p);
void fg_TypeAtomicCall()
{
	int Local = 0;
	fg_AtomicAnn(&gc_Int); // W [type1:Atomic] the parameter's level walked through the atomic
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: '_p' of 'fg_AtomicAnn' is declared DMibCastsAwayConst, so what is given to it may be changed, but here it is given 'gc_Int', which is declared const{{.*}}
	fg_AtomicAnn(&Local); // C [type1:Atomic]
}
void fg_TypeParen(int const (*_p), DMibCastsAwayConst int const (*_q), int const (*(*_pp)), DMibCastsAwayConst int const (*(*_qq)))
{
	*(int *)_p = 1; // W [type1:Paren]
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from what '_p' points to, which its callers may give as const; declare '_p' DMibCastsAwayConst so that they give only what ma{{.*}}
	*(int *)_q = 1; // C [type1:Paren]
	**(int **)_pp = 1; // W [type2:Paren]
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: const is taken away here from what '_pp' points to, which its callers may give as const; declare '_pp' DMibCastsAwayConst so that they give only what {{.*}}
	**(int **)_qq = 1; // C [type2:Paren]
}
void fg_TypeAuto(int const *_pC, DMibCastsAwayConst int const *_qC, int const **_ppC, DMibCastsAwayConst int const **_qqC)
{
	auto p = _pC;
	*(int *)p = 1; // W [type1:Auto]
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from what '_pC' points to, which its callers may give as const; declare '_pC' DMibCastsAwayConst so that they give only what {{.*}}
	auto q = _qC;
	*(int *)q = 1; // C [type1:Auto]
	auto pp = _ppC;
	**(int **)pp = 1; // W [type2:Auto]
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: const is taken away here from what '_ppC' points to, which its callers may give as const; declare '_ppC' DMibCastsAwayConst so that they give only wha{{.*}}
	auto qq = _qqC;
	**(int **)qq = 1; // C [type2:Auto]
}
template <class T>
void fg_TypeSubst(T _p, DMibCastsAwayConst T _q, T *_pp, DMibCastsAwayConst T *_qq)
{
	*(int *)_p = 1; // W [type1:SubstTemplateTypeParm]
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from what '_p' points to, which its callers may give as const; declare '_p' DMibCastsAwayConst so that they give only what ma{{.*}}
	*(int *)_q = 1; // C [type1:SubstTemplateTypeParm]
	**(int **)_pp = 1; // W [type2:SubstTemplateTypeParm]
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: const is taken away here from what '_pp' points to, which its callers may give as const; declare '_pp' DMibCastsAwayConst so that they give only what {{.*}}
	**(int **)_qq = 1; // C [type2:SubstTemplateTypeParm]
}
template void fg_TypeSubst<int const *>(int const *, int const *, int const **, int const **);
void fg_TypeDecayed(int const _a[], DMibCastsAwayConst int const _b[])
{
	*(int *)_a = 1; // W [type1:Decayed]
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from what '_a' points to, which its callers may give as const; declare '_a' DMibCastsAwayConst so that they give only what ma{{.*}}
	*(int *)_b = 1; // C [type1:Decayed]
}
void fg_LRefAnn(DMibCastsAwayConst int const &_r);
void fg_RRefAnn(DMibCastsAwayConst int const &&_r);
void fg_TypeReferences()
{
	int Local = 0;
	fg_LRefAnn(gc_Int); // W [type1:LValueReference]
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: '_r' of 'fg_LRefAnn' is declared DMibCastsAwayConst, so what is given to it may be changed, but here it is given 'gc_Int', which is declared const{{.*}}
	fg_LRefAnn(Local); // C [type1:LValueReference]
	fg_RRefAnn(fg_Move(gc_Int)); // W [type1:RValueReference]
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: '_r' of 'fg_RRefAnn' is declared DMibCastsAwayConst, so what is given to it may be changed, but here it is given 'gc_Int', which is declared const{{.*}}
	fg_RRefAnn(fg_Move(Local)); // C [type1:RValueReference]
}
struct CMP
{
	int m_V = 0;
};
void fg_TypeMemberPointer(CMP &_o, int const CMP::*_pm, DMibCastsAwayConst int const CMP::*_qm, int const CMP::**_ppm, DMibCastsAwayConst int const CMP::**_qqm)
{
	_o.*const_cast<int CMP::*>(_pm) = 1; // W [type1:MemberPointer]
// CHECK-MESSAGES: :[[@LINE-1]]:6: warning: const is taken away here from what '_pm' points to, which its callers may give as const; declare '_pm' DMibCastsAwayConst so that they give only what {{.*}}
	_o.*const_cast<int CMP::*>(_qm) = 1; // C [type1:MemberPointer]
	_o.*(*(int CMP::**)_ppm) = 1; // W [type2:MemberPointer]
// CHECK-MESSAGES: :[[@LINE-1]]:8: warning: const is taken away here from what '_ppm' points to, which its callers may give as const; declare '_ppm' DMibCastsAwayConst so that they give only wha{{.*}}
	_o.*(*(int CMP::**)_qqm) = 1; // C [type2:MemberPointer]
}

// ----- calls (after the fourth audit): every kind bound from the call node and
// the callee's type, the coroutine promise's calls too
struct CAwaitNow
{
	bool await_ready() const noexcept { return true; }
	void await_suspend(std::coroutine_handle<>) const noexcept {}
	void await_resume() const noexcept {}
};
struct CPromiseTask
{
	struct promise_type
	{
		promise_type() = default;
		promise_type(DMibCastsAwayConst int const &_Param) {}
		CPromiseTask get_return_object() { return {}; }
		std::suspend_never initial_suspend() noexcept { return {}; }
		std::suspend_never final_suspend() noexcept { return {}; }
		void unhandled_exception() {}
		void return_value(DMibCastsAwayConst int const *_p) {}
		CAwaitNow yield_value(DMibCastsAwayConst int const *_p) { return {}; }
		CAwaitNow await_transform(DMibCastsAwayConst int const *_p) { return {}; }
	};
};
CPromiseTask fg_PromiseReturn(bool _bConst) // W [call:PromiseConstructor] the coroutine's parameter, converted, given to the promise's constructor as a temporary made const
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: '_Param' of 'promise_type' is declared DMibCastsAwayConst, so what is given to it may be changed, but here it is given a temporary made const{{.*}}
{
	int Local = 0;
	if (_bConst)
		co_return &gc_Int; // W [call:PromiseReturn]
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: '_p' of 'return_value' is declared DMibCastsAwayConst, so what is given to it may be changed, but here it is given 'gc_Int', which is declared const{{.*}}
	co_return &Local; // C [call:PromiseReturn]
}
CPromiseTask fg_PromiseYield()
{
	int Local = 0;
	co_yield &gc_Int; // W [call:PromiseYield]
// CHECK-MESSAGES: :[[@LINE-1]]:11: warning: '_p' of 'yield_value' is declared DMibCastsAwayConst, so what is given to it may be changed, but here it is given 'gc_Int', which is declared const{{.*}}
	co_yield &Local; // C [call:PromiseYield]
	co_return nullptr;
}
CPromiseTask fg_PromiseAwait()
{
	int Local = 0;
	co_await &gc_Int; // W [call:AwaitTransform]
// CHECK-MESSAGES: :[[@LINE-1]]:11: warning: '_p' of 'await_transform' is declared DMibCastsAwayConst, so what is given to it may be changed, but here it is given 'gc_Int', which is declared cons{{.*}}
	co_await &Local; // C [call:AwaitTransform]
	co_return nullptr;
}
CPromiseTask fg_PromiseConstructed(int const &_Param) // W [call:PromiseConstructor] the coroutine's parameter given to the promise's constructor
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: '_Param' of 'promise_type' is declared DMibCastsAwayConst, so what is given to it may be changed, but here it is given what '_Param' refers to, which {{.*}}
{
	co_return nullptr;
}
CPromiseTask fg_PromiseConstructedOwn(int &_Param) // C [call:PromiseConstructor]
{
	co_return nullptr;
}
struct CExplicitObject
{
	void f_Change(DMibCastsAwayConst this CExplicitObject const &_Self);
	void f_Take(this CExplicitObject const &_Self, DMibCastsAwayConst int const *_p);
	static void operator()(DMibCastsAwayConst int const *_p);
};
void *operator new(unsigned long, DMibCastsAwayConst int const *_p);
void fg_CallKinds(CExplicitObject const &_c, CExplicitObject &_n)
{
	int Local = 0;
	_c.f_Change(); // W [call:ExplicitObject]
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: '_Self' of 'f_Change' is declared DMibCastsAwayConst, so what is given to it may be changed, but here it is given what '_c' refers to, which 'fg_CallK{{.*}}
	_n.f_Change(); // C [call:ExplicitObject]
	_n.f_Take(&gc_Int); // W [call:ExplicitObject]
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: '_p' of 'f_Take' is declared DMibCastsAwayConst, so what is given to it may be changed, but here it is given 'gc_Int', which is declared const{{.*}}
	_n.f_Take(&Local); // C [call:ExplicitObject]
	_n(&gc_Int); // W [call:StaticOperator] the object is no parameter
// CHECK-MESSAGES: :[[@LINE-1]]:5: warning: '_p' of 'operator()' is declared DMibCastsAwayConst, so what is given to it may be changed, but here it is given 'gc_Int', which is declared const{{.*}}
	_n(&Local); // C [call:StaticOperator]
	(void)new (&gc_Int) CEntry; // W [call:Placement]
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: '_p' of 'operator new' is declared DMibCastsAwayConst, so what is given to it may be changed, but here it is given 'gc_Int', which is declared const{{.*}}
	(void)new (&Local) CEntry; // C [call:Placement]
	(void)new (const_cast<int *>(&gc_Int)) CEntry; // W [call:Placement] the cast given to the parameter isn't made const again
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: '_p' of 'operator new' is declared DMibCastsAwayConst, so what is given to it may be changed, but here it is given 'gc_Int', which is declared const{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:13: warning: const is taken away here from 'gc_Int', which is declared const, so changing it through what is made here is undefined; declare it without const, or k{{.*}}
	(void)new (const_cast<int *>(static_cast<int const *>(&Local))) CEntry; // C [call:Placement]
}

// ----- unevaluated operands (after the fourth audit): what a selection doesn't
// select, the arguments of the builtins that don't evaluate them, the
// expressions of a statement's attributes
#define DRelaxConstexpr(d_Expression) __builtin_constant_p(d_Expression) ? d_Expression : d_Expression
int fg_UnevaluatedForms(int const *_pC)
{
	*__builtin_choose_expr(1, (int *)nullptr, const_cast<int *>(_pC)) = 1; // C [uneval:ChooseExpr] the arm it doesn't choose
	*__builtin_choose_expr(0, (int *)nullptr, const_cast<int *>(_pC)) = 1; // W [uneval:ChooseExpr] the arm it chooses
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: const is taken away here from what '_pC' points to, which its callers may give as const; declare '_pC' DMibCastsAwayConst so that they give only what {{.*}}
	*_Generic(0, int: (int *)nullptr, long: const_cast<int *>(_pC)) = 1; // C [uneval:GenericAssociation] not selected
	*_Generic(0L, int: (int *)nullptr, long: const_cast<int *>(_pC)) = 1; // W [uneval:GenericAssociation] selected
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: const is taken away here from what '_pC' points to, which its callers may give as const; declare '_pC' DMibCastsAwayConst so that they give only what {{.*}}
	(void)__builtin_constant_p(*const_cast<int *>(_pC) = 1); // C [uneval:Builtin]
	__builtin_assume((*const_cast<int *>(_pC) = 1) == 1); // C [uneval:Builtin]
	[[assume((*const_cast<int *>(_pC) = 1) == 1)]]; // C [uneval:Attribute]
	(void)((*const_cast<int *>(_pC) = 1) == 1); // W [uneval:Builtin] [uneval:Attribute] the same, evaluated
// CHECK-MESSAGES: :[[@LINE-1]]:11: warning: const is taken away here from what '_pC' points to, which its callers may give as const; declare '_pC' DMibCastsAwayConst so that they give only what {{.*}}
	return *(DRelaxConstexpr(const_cast<int *>(_pC))); // C [uneval:Builtin] every evaluated copy loaded
}

// ----- after the fifth audit: the C variadic tail of a member function called
// through a member pointer variable (its prototype from the member pointer's
// type), the builtins that stand for library functions on the default lists,
// `explicit(expr)` as a constant context
struct CVarMember
{
	void f_Var(int, ...);
};
void fg_MemberPointerVariadic(CVarMember &_o, CVarMember *_p, int const *_pC, int *_pN)
{
	void (CVarMember::*pm)(int, ...) = &CVarMember::f_Var;
	(_o.*pm)(1, _pC); // W [call:MemberPointerVariadic]
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: a pointer to const is given here to the C variable arguments of '', which read it back without const; give a pointer to non-const, or declare a parame{{.*}}
	(_o.*pm)(1, _pN); // C [call:MemberPointerVariadic]
	(_p->*pm)(1, _pC); // W [call:MemberPointerVariadic]
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: a pointer to const is given here to the C variable arguments of '', which read it back without const; give a pointer to non-const, or declare a parame{{.*}}
	(_p->*pm)(1, _pN); // C [call:MemberPointerVariadic]
}
void fg_BuiltinLibrary(int const *_pC, int *_pN, char const *_sC, char *_sN)
{
	*(int *)__builtin_memchr(_pC, 0, 4) = 0; // W [call:BuiltinLibrary] memchr
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: parameter 1 of '__builtin_memchr' is declared DMibCastsAwayConst, so what is given to it may be changed, but here it is given what '_pC' points to, wh{{.*}}
	*(int *)__builtin_memchr(_pN, 0, 4) = 0; // C [call:BuiltinLibrary]
	*__builtin_strchr(_sC, 0) = 0; // W [call:BuiltinLibrary] strchr
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: parameter 1 of '__builtin_strchr' is declared DMibCastsAwayConst, so what is given to it may be changed, but here it is given what '_sC' points to, wh{{.*}}
	*__builtin_strchr(_sN, 0) = 0; // C [call:BuiltinLibrary]
	*(int *)__builtin_assume_aligned(_pC, 16) = 1; // W [call:BuiltinLibrary] on the default list
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: parameter 1 of '__builtin_assume_aligned' is declared DMibCastsAwayConst, so what is given to it may be changed, but here it is given what '_pC' point{{.*}}
	*(int *)__builtin_assume_aligned(_pN, 16) = 1; // C [call:BuiltinLibrary]
}
void fg_BuiltinCopy()
{
	int *p = nullptr;
	int const *q = &gc_Int;
	int *r = &g_Int;
	__builtin___memcpy_chk(&p, &q, sizeof(p), sizeof(p)); // W [site:BuiltinCopy] the fortified memcpy
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: the bytes of a pointer to const are copied here into a pointer, a pointer to non-const; copy into a pointer to const{{.*}}
	__builtin___memcpy_chk(&p, &r, sizeof(p), sizeof(p)); // C [site:BuiltinCopy]
	__builtin___memmove_chk(&p, &q, sizeof(p), sizeof(p)); // W [site:BuiltinCopy]
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: the bytes of a pointer to const are copied here into a pointer, a pointer to non-const; copy into a pointer to const{{.*}}
	__builtin___memmove_chk(&p, &r, sizeof(p), sizeof(p)); // C [site:BuiltinCopy]
	__builtin_memcpy_inline(&p, &q, sizeof(p)); // W [site:BuiltinCopy]
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: the bytes of a pointer to const are copied here into a pointer, a pointer to non-const; copy into a pointer to const{{.*}}
	__builtin_memcpy_inline(&p, &r, sizeof(p)); // C [site:BuiltinCopy]
	__builtin___mempcpy_chk(&p, &q, sizeof(p), sizeof(p)); // W [site:BuiltinCopy]
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: the bytes of a pointer to const are copied here into a pointer, a pointer to non-const; copy into a pointer to const{{.*}}
	__builtin___mempcpy_chk(&p, &r, sizeof(p), sizeof(p)); // C [site:BuiltinCopy]
	(void)p;
}
constexpr int fg_KeepTable(int *_p) { return _p != nullptr ? 8 : 4; }
struct CExplicitCtor
{
	explicit(fg_KeepTable(const_cast<int *>(&gc_Constexpr)) == 8) CExplicitCtor(int); // W [const:Explicit]
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: const is taken away here from 'gc_Constexpr', which is declared const, so changing it through what is made here is undefined; declare it without const{{.*}}
	explicit(fg_KeepTable(const_cast<int *>(static_cast<int const *>(&g_Int))) == 8) CExplicitCtor(long); // C [const:Explicit]
};
