// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// A constructor template that passes its forwarding pack on to a member initializer (`mp_Data(fg_Forward<tfp_CParams>(p_Params)...)`,
// a shared pointer's counter making the exception it holds) needs no declaration of its own: what a pack parameter of an
// instantiation is given is judged by the declaration of the parameter it is forwarded to (DMibStaticStorage of the exception's
// class and file names), as forwardedKeeping does for DMibKeepsArgument (forwardsStaticStorage). A string literal given where the
// target declares static storage is clean; a pointer variable, given through the pack, is reported (a reference to a pointer is
// no static slot). W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
using ch8 = char;
struct CExcM
{
	CExcM(DMibStaticStorage ch8 const *_pClass, DMibStaticStorage ch8 const *_pFile, int _Line, ch8 const *_pText);
};
template <typename t_CType>
struct TCCounter
{
	template <typename ...tfp_CParams>
	TCCounter(tfp_CParams && ...p_Params) : mp_Data(NMib::fg_Forward<tfp_CParams>(p_Params)...) {}
	t_CType mp_Data;
};
void fg_Make()
{
	TCCounter<CExcM> Counter("CExcM", "file.cpp", 5, "Test"); // C: literals
}
struct CExcN
{
	CExcN(DMibStaticStorage ch8 const *_pClass, DMibStaticStorage ch8 const *_pFile, int _Line, ch8 const *_pText);
};
template <typename t_CType>
struct TCCounterB
{
	template <typename ...tfp_CParams>
	TCCounterB(tfp_CParams && ...p_Params) : mp_Data(NMib::fg_Forward<tfp_CParams>(p_Params)...) {}
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: '_pClass' is declared to point to what has static storage duration (DMibStaticStorage{{.*}}
	t_CType mp_Data;
};
void fg_MakeBad(ch8 const *_pDynamic)
{
	TCCounterB<CExcN> Counter(_pDynamic, "file.cpp", 5, "Test"); // W: a pointer variable, reported where it is forwarded
}
