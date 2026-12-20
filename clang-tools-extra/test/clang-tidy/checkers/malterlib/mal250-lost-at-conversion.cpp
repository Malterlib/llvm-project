// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// D26: a function whose declaration carries an annotation its callers rely on (DMibReturnsPart, DMibReturnsReachable,
// DMibForwardsArgument, DMibKeepsArgument, DMibKeepsGivenFunction and the DMibRunsGivenFunction family, on the function or
// a parameter) loses it when converted to a plain function pointer, a pointer to member function, or bound to a
// type-erased callable: a call through that gives back nothing of what it is given (KeptConstParameters), so the
// conversion is reported, as every lost annotation is, unless the receiving declaration (a parameter, here) carries the same
// annotation or the conversion goes through the explicit drop (a function declared DMibDropsAnnotation). An undeclared
// function needs nothing. W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
#include "malterlib-runs-in-place.h"
struct CD { int m_V = 0; };
CD const &fg_Part(DMibReturnsPart() CD const &_Arg);
CD const &fg_Reach(DMibReturnsReachable() CD const &_Arg);
CD const &fg_Fwd(DMibForwardsArgument CD const &_Arg);
CD const &fg_Plain(CD const &_Arg);
void fg_Keeps(DMibKeepsArgument CD const &_Arg);
void fg_RunsInPlace(DMibRunsGivenFunctionInPlace NMib::NFunction::TCFunction<void ()> const &_fFunction);
struct CHolder { DMibReturnsPart() CD const &f_Part() const; CD const &f_Plain() const; };
template <typename t_CFunction> void fg_Take(t_CFunction &&_Function);
template <typename t_CFunction> void fg_TakeInPlace(DMibRunsGivenFunctionInPlace t_CFunction &&_Function);
template <typename t_CFunction> void fg_TakeKept(DMibKeepsGivenFunction t_CFunction &&_Function);
template <typename t_CType> DMibDropsAnnotation t_CType &&fg_Drop(t_CType &&_Value);
void f1() { auto *pFn = fg_Part; (void)pFn; } // W: the decay of a function declared DMibReturnsPart
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'fg_Part' is declared DMibReturnsPart, which its callers rely on, but it is converted here to what carries no declaration{{.*}}
void f2() { auto *pFn = &fg_Reach; (void)pFn; } // W: DMibReturnsReachable
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'fg_Reach' is declared DMibReturnsReachable, which its callers rely on, but it is converted here{{.*}}
void f3() { auto *pFn = fg_Fwd; (void)pFn; } // W: DMibForwardsArgument
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'fg_Fwd' is declared DMibForwardsArgument, which its callers rely on, but it is converted here{{.*}}
void f4() { void (*pFn)(CD const &) = fg_Keeps; (void)pFn; } // W: DMibKeepsArgument
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'fg_Keeps' is declared DMibKeepsArgument, which its callers rely on, but it is converted here{{.*}}
void f5() { auto pMember = &CHolder::f_Part; (void)pMember; } // W: a pointer to member function, the object form
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'f_Part' is declared DMibReturnsPart, which its callers rely on, but it is converted here{{.*}}
void f6() { fg_Take(fg_Part); } // W: bound to a type-erased callable
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'fg_Part' is declared DMibReturnsPart, which its callers rely on, but it is converted here{{.*}}
void f7() { fg_TakeInPlace(fg_Part); } // W: the receiving parameter says it runs the callable in place, not what the callers of fg_Part rely on
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'fg_Part' is declared DMibReturnsPart, which its callers rely on, but it is converted here{{.*}}
void f8() { auto pMember = &CHolder::f_Plain; (void)pMember; } // C: undeclared
void f9() { auto *pFn = fg_Plain; (void)pFn; } // C: undeclared
void f10() { CD D; (void)fg_Part(D); } // C: a call
void f11() { auto *pFn = fg_Drop(&fg_Part); (void)pFn; } // C: the explicit drop
void f12() { fg_TakeInPlace(fg_Plain); } // C
// A function that only runs a callable given in place declares so, and is received by a parameter that says the same.
void fg_Runner(DMibRunsGivenFunctionInPlace NMib::NFunction::TCFunction<void ()> const &_fFunction);
void f13() { void (*pRunner)(NMib::NFunction::TCFunction<void ()> const &) = fg_Runner; (void)pRunner; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: 'fg_Runner' is declared DMibRunsGivenFunctionInPlace, which its callers rely on, but it is converted here{{.*}}

// D28: the parameters written in a function pointer's own declaration (a variable, data member or alias of pointer type)
// carry the parameter annotations, parameter by parameter: the conversion loses nothing when every annotation on the
// function's parameters is repeated there, and a call through such a pointer reads them as a declared function's.
void fg_AllocDebug(DMibKeepsArgument char const *_pFile, int _Line);
void fg_AllocPlain(char const *_pFile, int _Line);
struct CTable
{
	void (*m_fAllocDebug)(DMibKeepsArgument char const *_pFile, int _Line) = &fg_AllocDebug; // C: the same annotation on its parameter
	void (*m_fAllocLost)(char const *_pFile, int _Line) = &fg_AllocDebug; // W
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'fg_AllocDebug' is declared DMibKeepsArgument, which its callers rely on, but it is c{{.*}}
	void (*m_fAllocPlain)(char const *_pFile, int _Line) = &fg_AllocPlain; // C
};
using FAlloc = void (*)(DMibKeepsArgument char const *_pFile, int _Line);
FAlloc g_fAlias = fg_AllocDebug; // C: an alias that carries it
void fd1(CTable &o_Table) { o_Table.m_fAllocDebug = fg_AllocDebug; } // C
void fd2(CTable &o_Table) { o_Table.m_fAllocLost = fg_AllocDebug; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'fg_AllocDebug' is declared DMibKeepsArgument, which its callers rely on, but it is c{{.*}}
void fd3(CTable &o_Table)
{
	char Local[8] = {};
	o_Table.m_fAllocDebug(Local, 1); // W: a local given to a parameter the pointer's declaration says is kept
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'Local' ends with its scope, but what is kept here refers to it (given to a parameter{{.*}}
	o_Table.m_fAllocPlain(Local, 1); // C: nothing is said
}
