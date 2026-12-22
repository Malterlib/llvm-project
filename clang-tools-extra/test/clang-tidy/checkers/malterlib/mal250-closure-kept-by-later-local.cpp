// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// What a LOCAL keeps is kept until that local ends. A closure kept by a local object (a keeping parameter of its member or of
// its constructor, also through the function object made of the closure) that is destroyed no later than what the closure
// captures, a local declared AFTER it in the same scope or in a scope nested in it, doesn't keep it beyond: the holder is
// destroyed first. That holds through a closure kept by reference by the closure that is kept (a local closure captured by
// reference), and for a closure given by name. Reported still: the holder declared before what is captured, in an enclosing
// scope, a global, a parameter's referent, and a holder that is returned, stored or moved from. W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
using FFn = NMib::NFunction::TCFunction<void ()>;
struct CVec
{
	void f_Insert(DMibKeepsArgument FFn &&_f);
	FFn m_f;
};
struct CParams
{
	CParams(int _Name, DMibKeepsArgument FFn const &_fFactory);
	~CParams();
	int m_Name;
	FFn m_fFactory;
};
int fg_Color(int, int);
inline CVec g_Checks;
inline CVec *g_pChecks;
void fg_Chained(int _Flags)
{
	auto fColor = [&](int _S) { return fg_Color(_S, _Flags); };
	CVec Checks;
	Checks.f_Insert([&fColor] { fColor(1); }); // C: Checks ends before fColor and what it captures
}
void fg_Nested(int _Flags, bool _bNested)
{
	auto fColor = [&](int _S) { return fg_Color(_S, _Flags); };
	CVec Checks;
	if (_bNested)
	{
		auto fCheck = [&] { Checks.f_Insert([&fColor] { fColor(1); }); };
		fCheck(); // C: inserted from a nested closure
	}
}
void fg_Plain(int _Value)
{
	int Local = _Value;
	CVec Checks;
	Checks.f_Insert([&] { (void)Local; }); // C
}
void fg_Params(int _Name, FFn const &_fImpFactory)
{
	CParams Params(_Name, [&] { _fImpFactory(); }); // C: a closure over a const reference parameter, given to a local object's keeping constructor
	(void)Params.m_Name;
}
void fg_ParamsNamed(int _Name, FFn const &_fImpFactory)
{
	auto fFactory = [&] { _fImpFactory(); };
	CParams Params(_Name, fFactory); // C: named
	(void)Params.m_Name;
}
void fg_HolderFirst(int _Flags)
{
	CVec Checks;
	auto fColor = [&](int _S) { return fg_Color(_S, _Flags); };
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: '_Flags' ends with its scope, but a view of it (its address, a reference to it or to {{.*}}
	Checks.f_Insert([&fColor] { fColor(1); }); // W: the holder is declared before the closure it captures
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'fColor' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that capture{{.*}}
}
void fg_Global(int _Flags)
{
	auto fColor = [&](int _S) { return fg_Color(_S, _Flags); };
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: '_Flags' ends with its scope, but a view of it (its address, a reference to it or to {{.*}}
	g_Checks.f_Insert([&fColor] { fColor(1); }); // W: a global holds it
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'fColor' ends with its scope, but a view of it (its address, a reference to it or to {{.*}}
}
void fg_ParameterHolder(int _Flags, CVec &o_Checks)
{
	auto fColor = [&](int _S) { return fg_Color(_S, _Flags); };
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: '_Flags' ends with its scope, but a view of it (its address, a reference to it or to {{.*}}
	o_Checks.f_Insert([&fColor] { fColor(1); }); // W: a parameter's referent holds it
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'fColor' ends with its scope, but a view of it (its address, a reference to it or to {{.*}}
}
void fg_EnclosingScope(int _Flags)
{
	CVec Checks;
	{
		auto fColor = [&](int _S) { return fg_Color(_S, _Flags); };
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: '_Flags' ends with its scope, but a view of it (its address, a reference to it or to {{.*}}
		Checks.f_Insert([&fColor] { fColor(1); }); // W: the holder is in an enclosing scope
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'fColor' ends with its scope, but a view of it (its address, a reference to it or to {{.*}}
	}
}
CVec fg_Returned(int _Flags)
{
	auto fColor = [&](int _S) { return fg_Color(_S, _Flags); };
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: '_Flags' ends with its scope, but a view of it (its address, a reference to it or to {{.*}}
	CVec Checks;
	Checks.f_Insert([&fColor] { fColor(1); }); // W: the holder is returned
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'fColor' ends with its scope, but a view of it (its address, a reference to it or to {{.*}}
	return Checks;
}
void fg_Stored(int _Value)
{
	int Local = _Value;
	CVec Checks;
	Checks.f_Insert([&] { (void)Local; }); // W: the holder's address is stored
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'Local' ends with its scope, but a view of it (its address, a reference to it or to a{{.*}}
	g_pChecks = &Checks;
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'Checks' ends with its scope, but what is kept here refers to it (given to a paramete{{.*}}
}
