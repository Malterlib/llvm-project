// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// PROPOSAL §2.1, the misuse table: where DMibCastsAwayConst is allowed (C)
// and where it is a misuse reported at the declaration (W), which credits
// nothing.
#include "malterlib-cast-away-const.h"

struct CEntryLike { int m_Value = 0; };

// Param-V: a pointer by value, an integer by value; another by value.
void fg_PointerByValue(DMibCastsAwayConst int const *_p); // C
void fg_IntegerByValue(DMibCastsAwayConst umint _Bits); // C
void fg_ObjectByValue(DMibCastsAwayConst CEntryLike const _Value); // W
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: '_Value' is declared DMibCastsAwayConst, but a parameter by value is a copy of its own, whose const can't be taken away without undefined behaviour; t{{.*}}
void fg_ObjectByValueUse(DMibCastsAwayConst CEntryLike const _Value) // W
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: '_Value' is declared DMibCastsAwayConst, but a parameter by value is a copy of its own, whose const can't be taken away without undefined behaviour; t{{.*}}
{
	const_cast<CEntryLike &>(_Value).m_Value = 1; // W credited nowhere: a const object anyway
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: const is taken away here from '_Value', which is declared const, so changing it through what is made here is undefined; declare it without const, or k{{.*}}
}
// Param-P, Param-R: a type with const at some level; one without.
void fg_Pointer(DMibCastsAwayConst int *_p); // W no const
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: '_p' is declared DMibCastsAwayConst, but its type has no const to take away; remove the annotation{{.*}}
void fg_PointerToConstPointer(DMibCastsAwayConst int *const *_pp); // C
void fg_Reference(DMibCastsAwayConst int &_r); // W no const
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: '_r' is declared DMibCastsAwayConst, but it is a reference to an integer that isn't const, which has no const to take away, and an integer that holds {{.*}}
void fg_ConstReference(DMibCastsAwayConst int const &_r); // C
void fg_NoConstUse(DMibCastsAwayConst int &_r); // W no const
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: '_r' is declared DMibCastsAwayConst, but it is a reference to an integer that isn't const, which has no const to take away, and an integer that holds {{.*}}
// A forwarding reference: decided per instantiation, no report on one
// without const.
template <typename tf_CType>
void fg_Forwarding(DMibCastsAwayConst tf_CType &&_Value) // C
{
	(void)_Value;
}
void fg_Instantiate()
{
	int Value = 0;
	fg_Forwarding(Value); // C
	fg_Forwarding(static_cast<int const &>(Value)); // C
}
// Also of a pack (the second rules review's G, item 7): each instantiated
// parameter is the pattern's pack.
template <typename... tfp_CType>
void fg_ForwardingPack(DMibCastsAwayConst tfp_CType &&..._Values) // C
{
	((void)_Values, ...);
}
template <typename... tfp_CType>
void fg_ForwardingPackAfter(int _i, DMibCastsAwayConst tfp_CType &&..._Values) // C
{
	(void)_i;
	((void)_Values, ...);
}
template <typename... tfp_CType>
void fg_PointerPack(DMibCastsAwayConst tfp_CType *..._pValues) // C: as written it can have const in another instantiation
{
	((void)_pValues, ...);
}
// A type as written that can never have const at that level is a misuse in
// any instantiation; one that can have it in another instantiation isn't, in
// one that has none (a template used with a const and a non-const element
// type).
template <typename t_CData>
struct TCElements
{
	using CUserData = t_CData;
	void f_Alias(DMibCastsAwayConst CUserData *_pData) { (void)_pData; } // C
	void f_Reference(DMibCastsAwayConst t_CData &_Data) { (void)_Data; } // C
	void f_PointerToPointer(DMibCastsAwayConst t_CData **_ppData) { (void)_ppData; } // C
	void f_Never(DMibCastsAwayConst int *_pData) { (void)_pData; } // W written without const
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: '_pData' is declared DMibCastsAwayConst, but its type has no const to take away; remove the annotation{{.*}}
};
template struct TCElements<int>;
template struct TCElements<int const>;
void fg_InstantiatePack()
{
	int Value = 0;
	CEntryLike Entry;
	fg_ForwardingPack(Value); // C
	fg_ForwardingPack(Value, Entry); // C
	fg_ForwardingPack(static_cast<int const &>(Value), Entry); // C
	fg_ForwardingPackAfter(1, Entry, Value); // C
	fg_PointerPack(&Entry);
}

// Var, Static: a pointer, reference or integer; an object.
DMibCastsAwayConst inline int const *g_pVariable = nullptr; // C
DMibCastsAwayConst inline umint g_Bits = 0; // C
DMibCastsAwayConst inline CEntryLike g_Object; // W
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'g_Object' is declared DMibCastsAwayConst, but it is an object, not a pointer or reference to one; declare it without const, or mutable for a member{{.*}}
struct CStatic
{
	DMibCastsAwayConst static int const *ms_pStatic; // C
	DMibCastsAwayConst static CEntryLike ms_Object; // W
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'ms_Object' is declared DMibCastsAwayConst, but it is an object, not a pointer or reference to one; declare it without const, or mutable for a member{{.*}}
};

// Local: a reference, a pointer declared const itself, an integer declared
// const; any other.
void fg_Locals()
{
	int Value = 0;
	DMibCastsAwayConst int const &rLocal = Value; // C
	DMibCastsAwayConst int const *const pLocal = &Value; // C
	DMibCastsAwayConst umint const Bits = 0; // C
	DMibCastsAwayConst int const *pWritable = &Value; // W
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'pWritable' is declared DMibCastsAwayConst, but a local is checked only where it is given its value by its declaration; declare it a reference or a co{{.*}}
	DMibCastsAwayConst umint WritableBits = 0; // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'WritableBits' is declared DMibCastsAwayConst, but a local is checked only where it is given its value by its declaration; declare it a reference or a{{.*}}
	DMibCastsAwayConst CEntryLike Object; // W
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'Object' is declared DMibCastsAwayConst, but a local is checked only where it is given its value by its declaration; declare it a reference or a const{{.*}}
	(void)rLocal, (void)pLocal, (void)Bits, (void)pWritable, (void)WritableBits, (void)Object;
}

// Field, Mutable, Ref-F: a pointer, reference or integer member; by value.
struct CFields
{
	DMibCastsAwayConst int const *m_pField = nullptr; // C
	DMibCastsAwayConst int const &m_rField = g_Int; // C
	DMibCastsAwayConst umint m_Bits = 0; // C
	DMibCastsAwayConst mutable int const *m_pMutable = nullptr; // C
	DMibCastsAwayConst CEntryLike m_Object; // W
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'm_Object' is declared DMibCastsAwayConst, but it is an object, not a pointer or reference to one; declare it mutable instead{{.*}}
};

// Anon: a member of a union.
union UMembers
{
	DMibCastsAwayConst int const *m_pPointer; // W
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'm_pPointer' holds a pointer to const in a union with 'm_Bits', through which it is read back without const; take the union apart, or give both member{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:32: warning: 'm_pPointer' is declared DMibCastsAwayConst, but a member of a union shares its bytes with the others, through which what is put in it can't be told{{.*}}
	umint m_Bits;
};
struct CAnonymous
{
	union
	{
		DMibCastsAwayConst int const *m_pAnonymous; // W
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'm_pAnonymous' holds a pointer to const in a union with 'm_AnonymousBits', through which it is read back without const; take the union apart, or give {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:33: warning: 'm_pAnonymous' is declared DMibCastsAwayConst, but a member of a union shares its bytes with the others, through which what is put in it can't be told{{.*}}
		umint m_AnonymousBits;
	};
};

// Result: an integer result; any other.
DMibCastsAwayConst umint fg_IntegerResult(); // C
DMibCastsAwayConst int const *fg_PointerResult(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'fg_PointerResult' is declared DMibCastsAwayConst, but its result isn't an integer that holds a pointer; declare the parameter or object whose part it{{.*}}

// Fn: a const non-static member function; a non-const one; free or static;
// an explicit object parameter.
struct CFunctions
{
	DMibCastsAwayConst void f_Const() const; // C
	DMibCastsAwayConst void f_Mutable(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'f_Mutable' is declared DMibCastsAwayConst, but its object isn't const, so there is nothing to take away{{.*}}
	DMibCastsAwayConst static void fs_Static(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'fs_Static' is declared DMibCastsAwayConst, but it is called on no object; declare the parameter instead{{.*}}
	DMibCastsAwayConst void f_Explicit(this CFunctions const &_This); // C
	void f_ExplicitParameter(DMibCastsAwayConst this CFunctions const &_This); // C
	// Ctor: [KIND].
	DMibCastsAwayConst CFunctions(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'CFunctions' is declared with an annotation ('malterlib-casts-away-const') on a declaration kind it isn't for: it credits nothing; see the annotation'{{.*}}
	CFunctions(DMibCastsAwayConst int const &_Value); // C a constructor's parameter
	// Op: as Fn and as parameters.
	DMibCastsAwayConst bool operator==(CFunctions const &_Other) const; // C
	bool operator<(DMibCastsAwayConst CFunctions const &_Other) const; // C
	DMibCastsAwayConst CFunctions &operator=(CFunctions const &_Other); // W
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'operator=' is declared DMibCastsAwayConst, but its result isn't an integer that holds a pointer; declare the parameter or object whose part it return{{.*}}
	// Defaulted or deleted: [BODILESS].
	DMibCastsAwayConst bool operator!=(CFunctions const &_Other) const = default; // W
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'operator!=' is declared DMibCastsAwayConst, but has no body of its own to verify, being defaulted or deleted, which is a misuse: it credits nothing{{.*}}
	DMibCastsAwayConst void f_Deleted() const = delete; // W
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'f_Deleted' is declared DMibCastsAwayConst, but has no body of its own to verify, being defaulted or deleted, which is a misuse: it credits nothing{{.*}}
};
DMibCastsAwayConst void fg_Free(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'fg_Free' is declared DMibCastsAwayConst, but it is called on no object; declare the parameter instead{{.*}}

// Class, Alias, Enum: [KIND].
struct DMibCastsAwayConst CClass {}; // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'CClass' is declared with an annotation ('malterlib-casts-away-const') on a declaration kind it isn't for (a type alias, an enumeration, or a class wh{{.*}}
using TAlias DMibCastsAwayConst = int const *; // W
// CHECK-MESSAGES: :[[@LINE-1]]:7: warning: 'TAlias' is declared with an annotation ('malterlib-casts-away-const') on a declaration kind it isn't for (a type alias, an enumeration, or a class wh{{.*}}
enum DMibCastsAwayConst EEnum { EEnum_Value }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'EEnum' is declared with an annotation ('malterlib-casts-away-const') on a declaration kind it isn't for (a type alias, an enumeration, or a class whe{{.*}}

// A lambda or its parameter: [LAMBDA].
void fg_Lambdas()
{
	auto fLambda = [](DMibCastsAwayConst int const &_Value) { (void)_Value; }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: a lambda or one of its parameters is declared DMibCastsAwayConst, which on a lambda is a misuse: its body isn't verified as a function's, so nothing i{{.*}}
	(void)fLambda;
}

// A structured binding: [BINDING].
void fg_Binding(CEntryLike const &_Value)
{
	auto [Value DMibCastsAwayConst] = _Value; // W
// CHECK-MESSAGES: :[[@LINE-1]]:8: warning: 'Value' is a structured binding declared with an annotation ('malterlib-casts-away-const'), which on a binding is a misuse: a binding names a part of {{.*}}
	(void)Value;
}

// The first declaration: [FIRST].
void fg_Later(int const &_Value);
void fg_Later(DMibCastsAwayConst int const &_Value); // W
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: '_Value' is declared DMibCastsAwayConst here, but not where it is first declared, so the calls that see only that declaration don't know it; declare i{{.*}}
struct CLater
{
	void f_Later() const;
};
DMibCastsAwayConst void CLater::f_Later() const {} // W
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'f_Later' is declared DMibCastsAwayConst here, but not where it is first declared, so the calls that see only that declaration don't know it; declare {{.*}}
extern int const *g_pLater;
DMibCastsAwayConst int const *g_pLater = nullptr; // W
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'g_pLater' is declared DMibCastsAwayConst here, but not where it is first declared, so the calls that see only that declaration don't know it; declare{{.*}}

// Override: allowed where every function it overrides carries it; an override
// without it where its base has it is fine.
struct CBase
{
	virtual void f_Set(DMibCastsAwayConst int const &_Value);
	virtual void f_Plain(int const &_Value);
	DMibCastsAwayConst virtual void f_Object() const;
	virtual void f_PlainObject() const;
};
struct CDerived : CBase
{
	void f_Set(DMibCastsAwayConst int const &_Value) override; // C
	void f_Plain(DMibCastsAwayConst int const &_Value) override; // W
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: '_Value' of 'f_Plain' is declared DMibCastsAwayConst, but the same parameter of 'f_Plain', which it overrides, isn't, so calls through 'f_Plain' give {{.*}}
	void f_Object() const override; // C stricter
	DMibCastsAwayConst void f_PlainObject() const override; // W
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'f_PlainObject' is declared DMibCastsAwayConst, but 'f_PlainObject', which it overrides, isn't, so calls through 'f_PlainObject' give it what they kee{{.*}}
};
