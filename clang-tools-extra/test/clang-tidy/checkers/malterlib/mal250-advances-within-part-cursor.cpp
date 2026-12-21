// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// A parser's cursor declared DMibAdvancesWithin and the source of the result too (DMibReturnsPart()): what the cursor holds is
// always a pointer within the text it held when called (the stores into it are verified to keep it there), so a load of it, a
// local copy advanced from it, and what is returned from them are a part of what the argument designates; and a slot given by
// reference to such a cursor still holds a pointer into the same text afterwards, so a caller's own parameter declared so
// still gives a part. A result that isn't derived from the cursor, or a slot given to a cursor not declared DMibAdvancesWithin,
// isn't. W: reported, C: clean.
#include "malterlib-actor-phase.h"
typedef char CChar;
struct COption { int m_Value; };
CChar const *fp_GetNextParse(COption &_NewParse, DMibAdvancesWithin DMibReturnsPart() CChar const *&_pParse)
{
	CChar const *pParse = _pParse;
	while (*pParse == ' ')
		++pParse;
	CChar const *pStart = pParse;
	if (*pParse == '-')
	{
		_pParse = pParse + 1;
		return pStart; // C: a pointer advanced within the text
	}
	_pParse = pParse;
	return pParse; // C
}
CChar const *fp_Other(DMibAdvancesWithin DMibReturnsPart() CChar const *&_pParse, CChar const *_pOther)
{
	return _pOther; // W: not derived from the cursor
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'fp_Other' is declared to return a part of what it is given (DMibReturnsPart), but wh{{.*}}
}
CChar const *fs_ParseOptions(DMibReturnsPart() CChar const *_pParse)
{
	CChar const *pRet = _pParse;
	while (_pParse)
	{
		COption Option;
		pRet = fp_GetNextParse(Option, _pParse);
	}
	return pRet; // C: the cursor stayed within the text
}
CChar const *fp_Plain(COption &_NewParse, CChar const *&_pParse);
CChar const *fs_Plain(DMibReturnsPart() CChar const *_pParse)
{
	COption Option;
	return fp_Plain(Option, _pParse); // W: the slot was given to a cursor not declared DMibAdvancesWithin
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'fs_Plain' is declared to return a part of what it is given (DMibReturnsPart), but wh{{.*}}
}
CChar const *fp_ParseRecursive(DMibReturnsPart() CChar const *_pParse, int _Depth)
{
	CChar const *pParse = _pParse;
	while (*pParse && *pParse != ')')
	{
		if (*pParse == '(')
			pParse = fp_ParseRecursive(pParse + 1, _Depth + 1);
		else
			++pParse;
	}
	return pParse; // C: where it stopped parsing, advanced from the parameter
}
