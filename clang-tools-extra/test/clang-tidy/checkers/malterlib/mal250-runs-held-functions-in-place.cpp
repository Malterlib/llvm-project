// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase,malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// DMibRunsHeldFunctionsInPlace on a parameter that is a container of callables (p73): the function runs what the container holds only
// before it returns and keeps none. Verified in its body (an element is only called, tested or given on in place). A closure
// stored into a LOCAL container that is only given to such parameters is in place. (W: reported, C: clean.)
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
#include "malterlib-runs-in-place.h"
using namespace NMib;
struct CCommand { int m_iArgument; };
using FHandler = NFunction::TCFunction<void (CCommand &)>;
struct CNode { int m_Key; FHandler m_fHandler; };
struct CHandlers
{
	struct CIterator { CNode &operator * () const; CNode *operator -> () const; CIterator &operator ++ (); bool operator != (CIterator const &) const; explicit operator bool () const; CNode *m_pNode; };
	FHandler &operator [] (char const *_pName);
	FHandler *f_FindEqual(char const *_pName);
	void f_Insert(char const *_pName, DMibKeepsArgument FHandler &&_fHandler);
	void f_Register(char const *_pName, FHandler &&_fHandler);
	bool f_Exists(char const *_pName) const;
	bool f_IsEmpty() const;
	int f_GetLen() const;
	void f_CopyTo(CHandlers &o_Other) const;
	CIterator f_GetIterator();
	CIterator begin();
	CIterator end();
	CNode *m_pFirst;
};
inline FHandler g_fKept;
inline FHandler *g_pKept;
inline CHandlers g_Handlers;
template <typename tf_FFunction> void fg_RunInPlace(DMibRunsGivenFunctionInPlace tf_FFunction &&_f) { CCommand Command; _f(Command); }

// The body of the function that runs them.
void fg_Parse(DMibRunsHeldFunctionsInPlace CHandlers &_Handlers, CCommand &_Command)
{
	if (_Handlers.f_IsEmpty() || _Handlers.f_GetLen() > 100)
		return;
	if (_Handlers.f_Exists("a"))
		_Handlers["a"](_Command); // C: called
	if (auto *pHandler = _Handlers.f_FindEqual("b"))
		(*pHandler)(_Command); // C: found, and called
	auto &fHandler = _Handlers["c"];
	if (fHandler)
		fHandler(_Command); // C: tested, and called
	for (auto &Node : _Handlers)
		Node.m_fHandler(_Command); // C: each called
	for (auto iHandler = _Handlers.f_GetIterator(); iHandler; ++iHandler)
		iHandler->m_fHandler(_Command); // C
	fg_RunInPlace(_Handlers["d"]); // C: given on in place
	auto fRun = [&] { _Handlers["e"](_Command); };
	fRun(); // C: in a closure in place
	_Handlers["f"] = FHandler(); // C: replaced
}
void fg_ParseAll(DMibRunsHeldFunctionsInPlace CHandlers &_Handlers) { CCommand Command; fg_Parse(_Handlers, Command); } // C: declared the same
void fg_ParseCopy(DMibRunsHeldFunctionsInPlace CHandlers _Handlers) { CCommand Command; _Handlers["a"](Command); } // C: by value
void fg_KeepsElement(DMibRunsHeldFunctionsInPlace CHandlers &_Handlers) { g_fKept = _Handlers["a"]; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:85: warning: 'fg_KeepsElement' is declared to run the callables '_Handlers' holds only before it returns and to keep none ({{.*}}
void fg_KeepsAddress(DMibRunsHeldFunctionsInPlace CHandlers &_Handlers) { g_pKept = &_Handlers["a"]; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:86: warning: 'fg_KeepsAddress' is declared to run the callables '_Handlers' holds only before it returns and to keep none ({{.*}}
void fg_KeepsFound(DMibRunsHeldFunctionsInPlace CHandlers &_Handlers) { auto *pFound = _Handlers.f_FindEqual("a"); g_pKept = pFound; } // W: through a local
// CHECK-MESSAGES: :[[@LINE-1]]:126: warning: 'fg_KeepsFound' is declared to run the callables '_Handlers' holds only before it returns and to keep none (DM{{.*}}
void fg_KeepsInLoop(DMibRunsHeldFunctionsInPlace CHandlers &_Handlers)
{
	for (auto &Node : _Handlers)
		g_fKept = fg_Move(Node.m_fHandler); // W: moved out
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'fg_KeepsInLoop' is declared to run the callables '_Handlers' holds only before it returns and to keep none (D{{.*}}
}
void fg_KeepsContainer(DMibRunsHeldFunctionsInPlace CHandlers &_Handlers) { g_Handlers = _Handlers; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:90: warning: 'fg_KeepsContainer' is declared to run the callables '_Handlers' holds only before it returns and to keep none{{.*}}
void fg_CopiesTo(DMibRunsHeldFunctionsInPlace CHandlers &_Handlers) { _Handlers.f_CopyTo(g_Handlers); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:71: warning: 'fg_CopiesTo' is declared to run the callables '_Handlers' holds only before it returns and to keep none (DMib{{.*}}
void fg_Throws(DMibRunsHeldFunctionsInPlace CHandlers &_Handlers) { throw _Handlers["a"]; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:75: warning: 'fg_Throws' is declared to run the callables '_Handlers' holds only before it returns and to keep none (DMibRu{{.*}}
void fg_Unknown(CHandlers &_Handlers);
void fg_GivesOn(DMibRunsHeldFunctionsInPlace CHandlers &_Handlers) { fg_Unknown(_Handlers); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: 'fg_GivesOn' is declared to run the callables '_Handlers' holds only before it returns and to keep none (DMibR{{.*}}
FHandler fg_Returns(DMibRunsHeldFunctionsInPlace CHandlers &_Handlers) { return _Handlers["a"]; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: 'fg_Returns' is declared to run the callables '_Handlers' holds only before it returns and to keep none (DMibR{{.*}}
void fg_ClosureLeaves(DMibRunsHeldFunctionsInPlace CHandlers &_Handlers)
{
	g_fKept = [&_Handlers](CCommand &_Command) { _Handlers["a"](_Command); }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'fg_ClosureLeaves' is declared to run the callables '_Handlers' holds only before it returns and to keep none {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:47: warning: 'fg_ClosureLeaves' is declared to run the callables '_Handlers' holds only before it returns and to keep none {{.*}}
}

// The callers.
int fg_Stored(int _Value)
{
	int Result = 0;
	int Later = _Value;
	CHandlers Handlers;
	Handlers["a"] = [&](CCommand &_Command) { Result = _Command.m_iArgument + Later; }; // C (reported as on the pushed head)
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'Later' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure th{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:19: warning: 'Result' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure t{{.*}}
	Handlers["b"] = Handlers["c"] = [&](CCommand &_Command) { Result += _Command.m_iArgument; }; // C: two elements of it (reported as on the pushed head)
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'Result' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure t{{.*}}
	Handlers.f_Insert("d", [&](CCommand &_Command) { Result += Later; }); // C: given to a parameter that keeps it in the object
	auto fNamed = [&](CCommand &_Command) { Result -= Later; }; // (reported as on the pushed head)
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'Later' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure th{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:17: warning: 'Result' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure t{{.*}}
	Handlers["e"] = fNamed; // C: by name
	CCommand Command;
	fg_Parse(Handlers, Command);
	fg_ParseCopy(Handlers);
	return Result;
}
int fg_InClosure(int _Value)
{
	int Result = 0;
	int Later = _Value;
	CHandlers Handlers;
	Handlers["a"] = [&](CCommand &_Command) { Result = Later; }; // C: the container used in a closure in place (reported as on the pushed head)
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'Later' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure th{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:19: warning: 'Result' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure t{{.*}}
	auto fParse = [&] { fg_ParseAll(Handlers); };
	fParse();
	return Result;
}
void fg_AlsoUnknown(int _Value)
{
	CHandlers Handlers;
	int Later = _Value;
	Handlers["a"] = [&](CCommand &_Command) { Later = 1; }; // W: also given to what isn't declared so
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'Later' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure th{{.*}}
	fg_ParseAll(Handlers);
	fg_Unknown(Handlers);
}
CHandlers fg_Returned(int _Value)
{
	CHandlers Handlers;
	int Later = _Value;
	Handlers["a"] = [&](CCommand &_Command) { Later = 1; }; // W: the container is returned
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'Later' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure th{{.*}}
	fg_ParseAll(Handlers);
	return Handlers;
}
void fg_CopiedOut(int _Value)
{
	CHandlers Handlers;
	int Later = _Value;
	Handlers["a"] = [&](CCommand &_Command) { Later = 1; }; // W: an element copied out
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'Later' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure th{{.*}}
	fg_ParseAll(Handlers);
	g_fKept = Handlers["a"];
}
void fg_Global(int _Value)
{
	int Later = _Value;
	g_Handlers["a"] = [&](CCommand &_Command) { Later = 1; }; // W: not a local container
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'Later' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure th{{.*}}
	fg_ParseAll(g_Handlers);
}
void fg_Undeclared(int _Value)
{
	CHandlers Handlers;
	int Later = _Value;
	Handlers.f_Register("a", [&](CCommand &_Command) { Later = 1; }); // W: nothing says the object keeps it
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'Later' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure th{{.*}}
	fg_ParseAll(Handlers);
}
void fg_InnerScope(int _Value)
{
	CHandlers Handlers;
	{
		int Inner = _Value;
		Handlers["a"] = [&](CCommand &_Command) { Inner = 1; }; // W: run after what it captures has ended
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'Inner' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure th{{.*}}
	}
	fg_ParseAll(Handlers);
}

// Misuses.
NConcurrency::TCFuture<int> fg_Coroutine(DMibRunsHeldFunctionsInPlace CHandlers _Handlers) { co_return 1; } // W: returns before it runs them
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: '_Handlers' is declared DMibRunsHeldFunctionsInPlace, but 'fg_Coroutine' is a coroutine, on which that is a mi{{.*}}
struct CParser { DMibRunsHeldFunctionsInPlace CHandlers m_Handlers; }; // W: a member
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'm_Handlers' is declared with an annotation ('malterlib-runs-held-functions-in-place') on a declaration kind i{{.*}}
