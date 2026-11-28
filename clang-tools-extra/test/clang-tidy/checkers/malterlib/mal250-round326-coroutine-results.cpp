// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 326: a result annotation on a coroutine (by its result type, a
// future or a class with a promise_type) is a misuse, reported at the
// declaration and credited nowhere; DMibStaticStorage is the one exception
// (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
struct CEntry { int m_Value = 0; };
inline CEntry g_Static;
namespace NR326
{
	template <typename T> struct TCPool { T *f_GetFirst(); };
	struct CGenerator
	{
		struct promise_type;
	};
}
struct CResults : CPhaseActor
{
	DMibReturnsPart(mp_Fixed) TCFuture<CEntry const *> f_Part(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'f_Part' is a coroutine declared to return a part of what it is given (DMibReturnsPart), which on a coroutine is a misuse{{.*}}
	DMibReturnsPart() TCFuture<CEntry const *> f_PartOfObject(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'f_PartOfObject' is a coroutine declared to return a part{{.*}}
	DMibActorEntriesOf(mp_Pool) TCFuture<CEntry *> f_Entry(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'f_Entry' is a coroutine declared to give an entry (DMibActorEntriesOf), which on a coroutine is a misuse{{.*}}
	DMibReturnsPart() NR326::CGenerator f_Generator(); // W a coroutine by its promise_type
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'f_Generator' is a coroutine declared to return a part{{.*}}
	DMibStaticStorage TCFuture<CEntry const *> f_Static() { co_return &g_Static; } // C the one exception
	DMibSetInConstructor NR326::TCPool<CEntry> mp_Fixed;
	DMibActorEntries(Destroy) NR326::TCPool<CEntry> mp_Pool;
};
TCFuture<CEntry const *> fg_ParameterPart(DMibReturnsPart() CEntry const *_pEntry); // W
// CHECK-MESSAGES: :[[@LINE-1]]:75: warning: '_pEntry' is declared to be what 'fg_ParameterPart' returns a part of (DMibReturnsPart), but 'fg_ParameterPart' is a coroutine{{.*}}
// Round 327: of a template whose result type is dependent, as its
// instantiations are.
template <typename T> TCFuture<T const *> fg_TemplatePart(DMibReturnsPart() T const *_p); // W
// CHECK-MESSAGES: :[[@LINE-1]]:86: warning: '_p' is declared to be what 'fg_TemplatePart' returns a part of (DMibReturnsPart), but 'fg_TemplatePart' is a coroutine{{.*}}
inline auto g_TemplatePart = fg_TemplatePart(&g_Static);
