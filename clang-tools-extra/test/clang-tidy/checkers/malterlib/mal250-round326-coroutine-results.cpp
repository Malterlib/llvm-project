// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 326: a result annotation on a coroutine is a misuse, reported at the
// declaration and credited nowhere; DMibStaticStorage is the one exception
// (lines marked // W must warn, // C must stay clean). A body decides that it
// is one; without one that is, a function whose result type has a promise may
// be one by its declaration, which is reported too (R355 (c)), unless it is
// declared DMibNotCoroutine.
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
	DMibReturnsPart(mp_Fixed) TCFuture<CEntry const *> f_Part() { co_return nullptr; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'f_Part' is a coroutine declared to return a part of what it is given (DMibReturnsPart), which on a coroutine is a misuse{{.*}}
	DMibReturnsPart() TCFuture<CEntry const *> f_PartOfObject() { co_return nullptr; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'f_PartOfObject' is a coroutine declared to return a part{{.*}}
	DMibActorEntriesOf(mp_Pool) TCFuture<CEntry *> f_Entry() { co_return nullptr; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'f_Entry' is a coroutine declared to give an entry (DMibActorEntriesOf), which on a coroutine is a misuse{{.*}}
	DMibReturnsPart() NR326::CGenerator f_Generator(); // W no coroutine by its body (it isn't seen), a part in a type that can refer to nothing
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'f_Generator' is declared to return a part of what it is given (DMibReturnsPart), but it returns 'NR326::CGenerator', which can't refer to an{{.*}}
	DMibReturnsPart(mp_Fixed) TCFuture<CEntry const *> f_PartDeclared(); // W its result has a promise: by its declaration it may be a coroutine, a body here or not (R355 (c))
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'f_PartDeclared' is declared DMibReturnsPart, but what it returns is a type with a promise, so by its declaration it may be a coroutine, and {{.*}}
	DMibStaticStorage TCFuture<CEntry const *> f_Static() { co_return &g_Static; } // C the one exception
	DMibSetInConstructor NR326::TCPool<CEntry> mp_Fixed;
	DMibActorEntries(Destroy) NR326::TCPool<CEntry> mp_Pool;
};
TCFuture<CEntry const *> fg_ParameterPart(DMibReturnsPart() CEntry const *_pEntry) { co_return _pEntry; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:75: warning: '_pEntry' is declared to be what 'fg_ParameterPart' returns a part of (DMibReturnsPart), but 'fg_ParameterPart' is a coroutine{{.*}}
TCFuture<CEntry const *> fg_ParameterPartDeclared(DMibReturnsPart() CEntry const *_pEntry); // W its result has a promise: by its declaration it may be a coroutine, a body here or not (R355 (c))
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: '_pEntry' is declared DMibReturnsPart, but what 'fg_ParameterPartDeclared' returns is a type with a promise, so by its declaration it may be {{.*}}
// Round 327: of a template, as its body is written.
template <typename T> TCFuture<T const *> fg_TemplatePart(DMibReturnsPart() T const *_p) { co_return _p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:86: warning: '_p' is declared to be what 'fg_TemplatePart' returns a part of (DMibReturnsPart), but 'fg_TemplatePart' is a coroutine{{.*}}
inline auto g_TemplatePart = fg_TemplatePart(&g_Static);
// K12: a function returning a reference to a future is no coroutine (its body isn't one).
template <typename T> struct TCFirstOf { T m_First; DMibReturnsPart() T &f_GetFirst() { return m_First; } }; // C
inline void fg_UseFirstOf(TCFirstOf<TCFuture<void>> &_Futures, TCFirstOf<int> &_Values) { (void)_Futures.f_GetFirst(); _Values.f_GetFirst() = 1; }
