// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 344, entries-of findings 1 and 2: inside the braces of an aggregate
// collection each field or element is judged by the SAME routine as a
// collection-call argument: null of any pointer type, a proven entry, a key,
// a nested aggregate walked the same way, or the collection's own type made
// empty; a default-constructed object of any other class isn't empty (lines
// marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
struct CEntry { int m_Value = 0; CIntrusiveTestLink m_TestLink; };
inline CEntry g_Foreign;
struct CHead { CEntry *m_pFirst = &g_Foreign; };
class CHeadClass { public: CEntry *m_pFirst = &g_Foreign; private: int m_n = 0; };
struct CPlainHead { CEntry *m_pFirst = nullptr; int m_Count = 0; };
struct CKey { int m_Values[2] = {}; bool m_bFlag = false; };
struct CFn { void (*m_fp)() = nullptr; void operator()() const; };
namespace NB
{
	template <typename T> struct DMibIntrusiveCollection TCNested { using value_type = T; T *f_GetFirst(); T const *f_GetFirst() const; CHead m_Head; };
	template <typename T> struct DMibIntrusiveCollection TCNestedClass { using value_type = T; T *f_GetFirst(); T const *f_GetFirst() const; CHeadClass m_Head; };
	template <typename T> struct DMibIntrusiveCollection TCNestedPlain { using value_type = T; T *f_GetFirst(); T const *f_GetFirst() const; CPlainHead m_Head; CKey m_Key; };
	template <typename T> struct DMibIntrusiveCollection TCNull
	{
		using value_type = T;
		T *f_GetFirst();
		T const *f_GetFirst() const;
		T *m_pFirst = nullptr;
		void *m_pRaw = nullptr;
		void (*m_fpOnEmpty)() = nullptr;
		int T::*m_pmKey = nullptr;
	};
	template <typename T> struct DMibIntrusiveCollection TCCallable { using value_type = T; T *f_GetFirst(); T const *f_GetFirst() const; T *m_pFirst = nullptr; CFn m_Fn; };
}
struct CApp : CDistributedAppActor
{
	CApp() : mp_Null{} {} // C (reported by 2d6580b4a66a)
	void f_Verify()
	{
		mp_Nested = NB::TCNested<CEntry>{}; // W a foreign entry in a nested aggregate
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'mp_Nested' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is giv{{.*}}
		mp_NestedClass = NB::TCNestedClass<CEntry>{}; // W (not reported by 2d6580b4a66a) a default-constructed class isn't empty
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'mp_NestedClass' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what i{{.*}}
		mp_NestedClass = {CHeadClass()}; // W (not reported by 2d6580b4a66a)
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'mp_NestedClass' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what i{{.*}}
		mp_NestedPlain = NB::TCNestedPlain<CEntry>{}; // C a nested aggregate of null and a key
		mp_Null = {}; // C (reported by 2d6580b4a66a)
		mp_Null = NB::TCNull<CEntry>{nullptr, nullptr, nullptr, nullptr}; // C (reported by 2d6580b4a66a)
		mp_Callable = NB::TCCallable<CEntry>{nullptr, CFn{}}; // W a callable written
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'mp_Callable' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is g{{.*}}
		mp_Callable = NB::TCCallable<CEntry>{nullptr, CFn()}; // W (not reported by 2d6580b4a66a)
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'mp_Callable' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is g{{.*}}
	}
	DMibActorEntries(Destroy) TCLinkedList<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) NB::TCNested<CEntry> mp_Nested;
	DMibActorEntriesOf(mp_Pool) NB::TCNestedClass<CEntry> mp_NestedClass;
	DMibActorEntriesOf(mp_Pool) NB::TCNestedPlain<CEntry> mp_NestedPlain;
	DMibActorEntriesOf(mp_Pool) NB::TCNull<CEntry> mp_Null;
	DMibActorEntriesOf(mp_Pool) NB::TCCallable<CEntry> mp_Callable;
};
