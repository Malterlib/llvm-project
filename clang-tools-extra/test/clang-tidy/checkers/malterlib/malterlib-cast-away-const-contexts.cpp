// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// The rule in each context: templates (per instantiation, reported once at
// the written location), macros, lambdas, coroutines, default arguments,
// constructors and implicit copies, actor calls.
#include "malterlib-cast-away-const.h"

using namespace NMib::NConcurrency;

// Templates: judged per instantiation, reported once where written.
template <typename tf_CType>
void fg_Template(tf_CType &_Value)
{
	const_cast<int &>(static_cast<int const &>(_Value)) = 1; // W only in the instantiations with a const tf_CType
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: const is taken away here from what '_Value' refers to, which its callers may give as const; declare '_Value' DMibCastsAwayConst so that they give only{{.*}}
}
template <typename tf_CType>
void fg_TemplateConst(tf_CType const &_Value)
{
	const_cast<tf_CType &>(_Value) = tf_CType(); // W once, though instantiated twice
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: const is taken away here from what '_Value' refers to, which its callers may give as const; declare '_Value' DMibCastsAwayConst so that they give only{{.*}}
}
template <typename tf_CType>
void fg_TemplateDeclared(DMibCastsAwayConst tf_CType const &_Value)
{
	const_cast<tf_CType &>(_Value) = tf_CType(); // C
}
template <typename tf_CType>
void fg_Uninstantiated(tf_CType const &_Value)
{
	const_cast<tf_CType &>(_Value) = tf_CType(); // C nothing instantiates it
}
void fg_Templates()
{
	int Value = 0;
	int const ConstValue = 0;
	fg_Template(Value);
	fg_Template(ConstValue);
	fg_TemplateConst(Value);
	fg_TemplateConst(1.0);
	fg_TemplateDeclared(Value); // C
	fg_TemplateDeclared(ConstValue); // W a const object
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: '_Value' of 'fg_TemplateDeclared' is declared DMibCastsAwayConst, so what is given to it may be changed, but here it is given 'ConstValue', which is d{{.*}}
	fg_TemplateDeclared<long>(1); // W a temporary made const
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: '_Value' of 'fg_TemplateDeclared' is declared DMibCastsAwayConst, so what is given to it may be changed, but here it is given a temporary made const{{.*}}
}
template <typename tf_CType>
struct TCHolder
{
	void f_Set(tf_CType const *_p) const { *const_cast<tf_CType *>(_p) = tf_CType(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: const is taken away here from what '_p' points to, which its callers may give as const; declare '_p' DMibCastsAwayConst so that they give only what ma{{.*}}
	tf_CType const *f_Find() const;
	tf_CType *f_Find() { return const_cast<tf_CType *>(static_cast<TCHolder const *>(this)->f_Find()); } // W not declared a part
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: const is taken away here from what 'f_Find' returns, which isn't declared to be a part of what it is given (DMibReturnsPart), so what it is can't be t{{.*}}
};
template struct TCHolder<int>;
template struct TCHolder<char>;

// Macros: a site in a macro's body is reported at the expansion, with a note
// in the macro (after the first audit); a site given as a macro's argument
// where it is written.
#define DUnconst(d_Value) const_cast<int &>(d_Value) // the note: written here
#define DUnconstParameter const_cast<int &>(_Value) // the note: written here
void fg_Macros(int const &_Value)
{
	DUnconst(_Value) = 1; // W at the expansion
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: const is taken away here from what '_Value' refers to, which its callers may give as const; declare '_Value' DMibCastsAwayConst so that they give only{{.*}}
// CHECK-MESSAGES: :{{[0-9]+}}:27: note: in the body of the macro expanded there, written here
	int Local = 0;
	DUnconst(static_cast<int const &>(Local)) = 1; // C
}
void fg_MacroBody(int const &_Value)
{
	DUnconstParameter = 1; // W at the expansion
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: const is taken away here from what '_Value' refers to, which its callers may give as const; declare '_Value' DMibCastsAwayConst so that they give only{{.*}}
// CHECK-MESSAGES: :{{[0-9]+}}:27: note: in the body of the macro expanded there, written here
}

// Lambdas and closures: a captured variable is a root declaration.
void fg_Lambdas(int const &_r, DMibCastsAwayConst int const &_rDeclared)
{
	auto fWrite = [&] { const_cast<int &>(_r) = 1; }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: const is taken away here from what '_r' refers to, which it may have been given as const; take the const away where it is given its value, or declare {{.*}}
	fWrite();
	auto fDeclared = [&] { const_cast<int &>(_rDeclared) = 1; }; // C
	fDeclared();
	auto fParameter = [](int const &_Value) { const_cast<int &>(_Value) = 1; }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: const is taken away here from what '_Value' refers to, which its callers may give as const; declare '_Value' DMibCastsAwayConst so that they give only{{.*}}
	fParameter(1);
	int Local = 0;
	auto fOwn = [&Local] { const_cast<int &>(static_cast<int const &>(Local)) = 1; }; // C
	fOwn();
}

// Coroutines.
TCFuture<int> fg_Coroutine(int const *_p)
{
	*const_cast<int *>(_p) = 1; // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from what '_p' points to, which its callers may give as const; declare '_p' DMibCastsAwayConst so that they give only what ma{{.*}}
	co_return 0;
}
TCFuture<int> fg_CoroutineDeclared(DMibCastsAwayConst int const *_p)
{
	*const_cast<int *>(_p) = 1; // C
	co_return 0;
}

// Default arguments: judged where written.
void fg_Default(DMibCastsAwayConst int const *_p = &gc_Int); // W
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: '_p' of 'fg_Default' is declared DMibCastsAwayConst, so what is given to it may be changed, but here it is given 'gc_Int', which is declared const{{.*}}
void fg_DefaultOwn(DMibCastsAwayConst int const *_p = &g_Int); // C
void fg_Defaults()
{
	fg_Default();
	fg_Default();
	fg_DefaultOwn();
}

// Constructors and implicit copies.
struct CTaker
{
	CTaker(DMibCastsAwayConst int const &_Value);
	CTaker(CTaker const &_Other) = default;
};
struct CCopier
{
	CCopier() = default;
	CCopier(DMibCastsAwayConst CCopier const &_Other);
	int m_Value = 0;
};
struct CHoldsCopier // W its implicit copy constructor gives what it copies from
// CHECK-MESSAGES: :[[@LINE-1]]:8: warning: '_Other' of 'CCopier' is declared DMibCastsAwayConst, so what is given to it may be changed, but here it is given what the implicit 'CHoldsCopier' cop{{.*}}
{
	CCopier m_Copier;
};
void fg_Constructors(int const &_r, CCopier const &_Copier, CHoldsCopier const &_Holder)
{
	int Local = 0;
	CTaker Own(Local); // C
	CTaker Given(_r); // W
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: '_Value' of 'CTaker' is declared DMibCastsAwayConst, so what is given to it may be changed, but here it is given what '_r' refers to, which 'fg_Constr{{.*}}
	CTaker *pNew = new CTaker(gc_Int); // W
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: '_Value' of 'CTaker' is declared DMibCastsAwayConst, so what is given to it may be changed, but here it is given 'gc_Int', which is declared const{{.*}}
	(void)pNew;
	CCopier Copy(_Copier); // W the copy constructor takes the const away
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: '_Other' of 'CCopier' is declared DMibCastsAwayConst, so what is given to it may be changed, but here it is given what '_Copier' refers to, which 'fg_{{.*}}
	CCopier OwnCopy;
	CCopier Second(OwnCopy); // C
	CHoldsCopier Holder(_Holder); // C reported in the implicit copy constructor, at the class
}
struct CInherits : CTaker
{
	using CTaker::CTaker;
};
void fg_Inheriting(int const &_r)
{
	CInherits Inherited(_r); // W through the inherited constructor
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: '_Value' of 'CTaker' is declared DMibCastsAwayConst, so what is given to it may be changed, but here it is given what '_r' refers to, which 'fg_Inheri{{.*}}
}

// Actor calls: each argument judged at the call, as given to the target.
struct CActorWithDeclared : CActor
{
	TCFuture<int> f_Take(DMibCastsAwayConst int const *_p);
};
TCFuture<int> fg_ActorCalls(TCActor<CActorWithDeclared> _Actor, int const *_p)
{
	int Local = 0;
	co_await _Actor(&CActorWithDeclared::f_Take, &Local); // C
	co_await _Actor(&CActorWithDeclared::f_Take, _p); // W
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: '_p' of 'f_Take' is declared DMibCastsAwayConst, so what is given to it may be changed, but here it is given what can't be told to allow it: give what{{.*}}
	co_return 0;
}
