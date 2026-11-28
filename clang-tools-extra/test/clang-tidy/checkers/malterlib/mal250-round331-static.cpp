// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 331, static-storage findings 3 and 4: only parentheses and implicit
// no-op conversions are looked through on the way into a proof; designates
// goes through a DMibStaticStorage conversion function to a reference, value
// through a substituted template parameter (lines marked // W must warn, //
// C must stay clean).
#include "malterlib-actor-phase.h"
using uintptr_t = unsigned long;
struct CDesc { int m_Value = 0; };
inline CDesc g_Desc;
CDesc const *fg_New();
void fg_Need(DMibStaticStorage CDesc const *_p);
void fg_NeedRef(DMibStaticStorage CDesc const &_Desc);
DMibStaticStorage TCFuture<CDesc const *> fg_Cast()
{
	uintptr_t Addr = 0;
	Addr += (uintptr_t)fg_New();
	co_return reinterpret_cast<CDesc const *&>(Addr); // W (not reported by 71f421aa469d)
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: 'fg_Cast' is declared to give what has static storage duration (DMibStaticStorage), but what it returns here may not{{.*}}
}
struct CConvert
{
	DMibStaticStorage operator CDesc const & () const;
	DMibStaticStorage operator CDesc const * () const;
};
void fg_Conversions(CConvert const &_Conv)
{
	fg_NeedRef(_Conv); // C (reported by 71f421aa469d)
	fg_Need(_Conv); // C
}
template <CDesc const *tp_pDesc>
void fg_Template()
{
	fg_Need(tp_pDesc); // C (reported by 71f421aa469d)
}
template void fg_Template<&g_Desc>();
