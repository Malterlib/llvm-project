// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// A local cursor given to a function declared DMibAdvancesWithin stays exact (what the callee leaves in it is a part of what
// it held) also where the call has a RESULT that is used: a number (an integer, a bool, an enumeration, a floating point
// value) is no view of the local's address and designates nothing given to the call. The store back into the parameter is a
// value within what it held. A result that can hold an address (a pointer, a reference, a class) is another case.
// W: reported, C: clean.
#include "malterlib-actor-phase.h"
void fg_Skip(DMibAdvancesWithin char const *&o_pCursor);
template <typename tf_CData, typename tf_CReturn>
tf_CReturn fg_ParseNum(DMibAdvancesWithin tf_CData const *&_pStr, tf_CReturn _FailValue);
long fg_ParseLong(DMibAdvancesWithin char const *&_pStr, long _FailValue);
bool fg_ParseBool(DMibAdvancesWithin char const *&_pStr);
double fg_ParseDouble(DMibAdvancesWithin char const *&_pStr);
enum class EParse { Ok, Failed };
EParse fg_ParseEnum(DMibAdvancesWithin char const *&_pStr);
char const *fg_ParseView(DMibAdvancesWithin char const *&_pStr);
void fb1(DMibAdvancesWithin char const *&_pParse) { char const *pParse = _pParse; fg_Skip(pParse); _pParse = pParse; } // C no result
void fb2(DMibAdvancesWithin char const *&_pParse) { char const *pParse = _pParse; long Value = fg_ParseNum(pParse, long(0)); (void)Value; _pParse = pParse; } // C a template, a number
void fb3(DMibAdvancesWithin char const *&_pParse) { char const *pParse = _pParse; long Value = fg_ParseLong(pParse, 0); (void)Value; _pParse = pParse; } // C a number
void fb4(DMibAdvancesWithin char const *&_pParse) { char const *pParse = _pParse; bool bValue = fg_ParseBool(pParse); (void)bValue; _pParse = pParse; } // C
void fb5(DMibAdvancesWithin char const *&_pParse) { char const *pParse = _pParse; double Value = fg_ParseDouble(pParse); (void)Value; _pParse = pParse; } // C
void fb6(DMibAdvancesWithin char const *&_pParse) { char const *pParse = _pParse; EParse Value = fg_ParseEnum(pParse); (void)Value; _pParse = pParse; } // C
template <typename t_CChar>
struct TCFormat
{
	template <typename tf_CData>
	tf_CData fp_Eval(DMibAdvancesWithin t_CChar const *&_pParse) const
	{
		t_CChar const *pParse = _pParse;
		if (*pParse == '$')
		{
			++pParse;
			long iValue = fg_ParseNum(pParse, long(0));
			(void)iValue;
		}
		_pParse = pParse;
		return tf_CData();
	}
};
template int TCFormat<char>::fp_Eval<int>(char const *&_pParse) const;
void fw1(DMibAdvancesWithin char const *&_pParse, char const *_pOther) { char const *pParse = _pOther; long Value = fg_ParseLong(pParse, 0); (void)Value; _pParse = pParse; } // W another pointer stored
// CHECK-MESSAGES: :[[@LINE-1]]:165: warning: '_pOther' is given by pointer to const, which callers trust not to be kept beyond the call, but what it designates is kept here{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:165: warning: '_pParse' is declared DMibAdvancesWithin, but what is stored into it here may not be within what it held when 'fw1' was called{{.*}}
void fw2(DMibAdvancesWithin char const *&_pParse) { char const *pParse = _pParse; char const *pView = fg_ParseView(pParse); _pParse = pView; } // W a pointer result is not a number
// CHECK-MESSAGES: :[[@LINE-1]]:135: warning: '_pParse' is declared DMibAdvancesWithin, but what is stored into it here may not be within what it held when 'fw2' was called{{.*}}
