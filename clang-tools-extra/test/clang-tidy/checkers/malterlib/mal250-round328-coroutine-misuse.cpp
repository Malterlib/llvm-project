// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 328, entries-of finding 5: the coroutine misuse of a dependent result
// type, decided by one routine, in the function, parameter and result forms
// (lines marked // W must warn, // C must stay clean). A coroutine by its body
// (K12): of a template, as written; a declaration whose body isn't seen may
// be one by its result type, which is reported too (R355 (c)).
#include "malterlib-actor-phase.h"
struct CEntry { int m_Value = 0; CIntrusiveTestLink m_Link; };
namespace NR328 { template <typename T> struct TCPool { T *f_GetFirst(); }; }
struct CMembers : CPhaseActor
{
	template <typename T> DMibActorEntriesOf(mp_Pool) T fp_CoT() { co_return nullptr; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'fp_CoT' is a coroutine declared to give an entry (DMibActorEntriesOf){{.*}}
	template <typename T> DMibActorEntriesOf(mp_Pool) TCFuture<T *> fp_CoA() { co_return nullptr; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: 'fp_CoA' is a coroutine declared to give an entry (DMibActorEntriesOf){{.*}}
	template <typename T> DMibReturnsPart() TCFuture<T const *> fp_CoPart() { co_return nullptr; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: 'fp_CoPart' is a coroutine declared to return a part{{.*}}
	template <typename T> DMibReturnsPart() TCFuture<T const *> fp_DeclaredPart(); // W its result has a promise: by its declaration it may be a coroutine, a body here or not (R355 (c))
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: 'fp_DeclaredPart' is declared DMibReturnsPart, but what it returns is a type with a promise, so by its declaration it may be a coroutine, and{{.*}}
	void f_Use()
	{
		(void)fp_CoT<TCFuture<CEntry *>>();
		(void)fp_CoA<CEntry>();
		(void)fp_CoPart<CEntry>();
		(void)fp_DeclaredPart<CEntry>();
	}
	DMibActorEntries(Destroy) NR328::TCPool<CEntry> mp_Pool;
};
template <typename T> struct TCHolder : CPhaseActor
{
	DMibReturnsPart(mp_Value) TCFuture<T const *> fp_CoMember() { co_return nullptr; } // W a member of a class template
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'fp_CoMember' is a coroutine declared to return a part{{.*}}
	DMibSetInConstructor T mp_Value;
};
inline void fg_UseHolder(TCHolder<int> &_Holder) { (void)_Holder.fp_CoMember(); }
