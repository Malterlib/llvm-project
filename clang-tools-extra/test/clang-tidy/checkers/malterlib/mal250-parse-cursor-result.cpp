// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// A parser step (TICStrParseType::fp_GetNextParse: a cursor that is only advanced, DMibAdvancesWithin, and an option object it
// fills) whose result is the advanced cursor: a function declared DMibReturnsPart() on its own cursor that returns that result is
// proven by the step's declaration of what it gives: the cursor parameter declared DMibReturnsPart() too (the value it holds,
// advanced). Undeclared, the result designates what the step is given (a local option object, the parser it is called on),
// which is reported. W: reported, C: clean.
#include "malterlib-actor-phase.h"
using CChar = char;
struct COption { struct { CChar m_Parse1; CChar m_Parse2; } m_ParseTypes; };
struct CParseDeclared
{
	CChar const *fp_GetNextParse(COption &_NewParse, DMibAdvancesWithin DMibReturnsPart() CChar const *&_pParse) const;
	static CChar const *fs_ParseOptions(CParseDeclared const &_Parser, DMibReturnsPart() CChar const *_pParse)
	{
		CChar const *pRet = _pParse;
		while (_pParse)
		{
			COption Option;
			pRet = _Parser.fp_GetNextParse(Option, _pParse);
		}
		return pRet; // C: the step declares that it gives its cursor's value
	}
};
struct CParseUndeclared
{
	CChar const *fp_GetNextParse(COption &_NewParse, DMibAdvancesWithin CChar const *&_pParse) const;
	static CChar const *fs_ParseOptions(CParseUndeclared const &_Parser, DMibReturnsPart() CChar const *_pParse)
	{
		CChar const *pRet = _pParse;
		while (_pParse)
		{
			COption Option;
			pRet = _Parser.fp_GetNextParse(Option, _pParse);
// CHECK-MESSAGES: :[[@LINE-1]]:11: warning: 'Option' ends with its scope, but what refers to it is kept here in 'pRet', which is {{.*}}
		}
		return pRet; // W: what the step returns isn't declared to be its cursor's
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: 'Option' ends with its scope, but a view of it (its address, a reference to it or to {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:10: warning: '_Parser' is given by reference to const, which callers trust not to be kept beyond t{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:10: warning: 'fs_ParseOptions' is declared to return a part of what it is given (DMibReturnsPart),{{.*}}
	}
};
