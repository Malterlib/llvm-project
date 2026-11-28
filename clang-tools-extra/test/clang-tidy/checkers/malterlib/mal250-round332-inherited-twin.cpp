// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=ACTOR -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 332, stable finding 3: whether the object of a member call is a
// declared owner is asked of its own type, before the conversion to the
// base the member function was inherited from, in list A and the credit
// (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
namespace NR332
{
	template <typename T> struct TCLinkedListBase
	{
		T *f_GetFirst();
		T const *f_GetFirst() const;
		void f_Clear();
	};
	template <typename T> struct TCLinkedList : TCLinkedListBase<T> {};
}
struct CApp : CPhaseActor
{
	void f_Read()
	{
		(void)mp_List.f_GetFirst(); // C (reported by e07b8e655b6f) the inherited const twin
		mp_List.f_Clear(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_List' is declared to change only while its object is made{{.*}}
	}
	TCFuture<int> f_Hold()
	{
		int const *p = mp_List.f_GetFirst();
		co_await fg_Suspend();
		co_return *p; // C (reported by e07b8e655b6f)
	}
	DMibSetInConstructor NR332::TCLinkedList<int> mp_List;
};
