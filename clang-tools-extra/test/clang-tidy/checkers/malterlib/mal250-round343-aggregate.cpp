// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 343, entries-of finding 2 (a false report): a brace construction of
// an aggregate collection is empty when every field is default-initialized
// to null or to a value that can't be an entry; a non-pointer field's
// default member initializer doesn't make it reported (lines marked // W
// must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
struct CEntry { int m_Value = 0; CIntrusiveTestLink m_TestLink; };
inline CEntry g_Foreign;
enum class EMode { Plain, Other };
namespace NB
{
	template <typename T> struct DMibIntrusiveCollection TCAgg
	{
		using value_type = T;
		T *f_GetFirst();
		T const *f_GetFirst() const;
		T *m_pFirst = nullptr;
		int m_Count = 0;
		bool m_bSorted = true;
		EMode m_Mode = EMode::Other;
		double m_Load = 0.5;
	};
	template <typename T> struct DMibIntrusiveCollection TCForeign
	{
		using value_type = T;
		T *f_GetFirst();
		T const *f_GetFirst() const;
		T *m_pFirst = &g_Foreign;
		int m_Count = 1;
	};
}
struct CApp : CDistributedAppActor
{
	CApp() : mp_Agg{} {} // C (reported by cc714de033be)
	void f_Verify()
	{
		mp_Agg = NB::TCAgg<CEntry>{}; // C (reported by cc714de033be)
		mp_Foreign = NB::TCForeign<CEntry>{}; // W a foreign entry
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'mp_Foreign' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is gi{{.*}}
	}
	DMibActorEntries(Destroy) TCLinkedList<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) NB::TCAgg<CEntry> mp_Agg;
	DMibActorEntriesOf(mp_Pool) NB::TCForeign<CEntry> mp_Foreign;
};
