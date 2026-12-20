// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// KeptConstParameters: the result of a call designates the arguments it is given only by declaration (a parameter declared
// DMibReturnsPart() or DMibForwardsArgument, a move or a forward): a call through a value, a function pointer, a pointer to
// member function or a block, names no function, and a type carries no such declaration, so its result designates nothing
// given to it. A type-erased function object's own call operator, which calls through a pointer and returns its result,
// is clean. A call of a function that IS declared to give its argument back stays what the declaration says.
// W: reported, C: clean.
#include "malterlib-actor-phase.h"
struct CD { int m_V = 0; };
struct CFn
{
	CD const *(*m_pFunction)(CD const &_Arg) = nullptr;
	CD const *f_Call(CD const &_Arg) const { return m_pFunction(_Arg); } // C
	CD const *operator () (CD const &_Arg) const { return (*m_pFunction)(_Arg); } // C
};
CD const *fg_ThroughPointer(CD const *(*_pFunction)(CD const &), CD const &_Arg) { return _pFunction(_Arg); } // C
struct CHolder { CD const *f_Get(CD const &_Arg) const; };
CD const *fg_ThroughMember(CHolder const &_Holder, CD const *(CHolder::*_pMember)(CD const &) const, CD const &_Arg) { return (_Holder.*_pMember)(_Arg); } // C
CD const &fg_Forward(DMibForwardsArgument CD const &_Arg);
CD const *fg_ForwardThrough(CD const *(*_pFunction)(CD const &), CD const &_Arg) { return _pFunction(fg_Forward(_Arg)); } // C: nothing is said of what the pointer returns
CD const &fg_Part(DMibReturnsPart() CD const &_Arg);
CD const &fg_Direct(CD const &_Arg) { return fg_Part(_Arg); } // W: a declared call gives its argument back
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: '_Arg' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is returned here; declare it DMibReturnsPart() if the result is meant to refer to the argument
CD const &fg_DirectUndeclared(CD const &_Arg) { return fg_Forward(_Arg); } // W: so does a forward
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: '_Arg' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is returned here; declare it DMibReturnsPart() if the result is meant to refer to the argument
