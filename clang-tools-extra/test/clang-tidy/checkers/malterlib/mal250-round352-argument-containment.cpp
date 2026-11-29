// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 352, entries-of finding 1: the argument test of list B is the
// credit's, literally one function (argumentCanGiveBack): an argument that
// holds an element by containment (a record holding an entry by value, an
// array of entries) can give it back and passes no call on an annotated
// collection without a proof, also given by reference to const and to a
// call with a const twin; a plain key passes (lines marked // W must warn, //
// C must stay clean).
#include "malterlib-actor-phase.h"
struct CEntry { int m_Value = 0; };
struct CKeyRec { int m_Key = 0; CEntry m_Entry; };
struct CPlainKey { int m_A = 0; int m_B = 0; };
namespace NC
{
	template <typename T> struct DMibIntrusiveCollection TCList
	{
		using value_type = T;
		T *f_Pop();
		void f_InsertLast(T *_p);
		void f_TakeFrom(CKeyRec &_Rec);
		void f_TakeConst(CKeyRec const &_Rec);
		void f_TakeTwin(CKeyRec &_Rec);
		void f_TakeTwin(CKeyRec &_Rec) const;
		void f_TakeRaw(T (&_Arr)[2]);
		void f_TakeKey(CPlainKey const &_Key);
		void f_TakeNumber(int _Key);
		struct CLink *m_pFirst = nullptr;
	};
}
struct CApp : CDistributedAppActor
{
	void f_Fill()
	{
		CKeyRec Local;
		mp_Free.f_TakeFrom(Local); // W (not reported by d30e1c652e01): holds an entry by value
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not {{.*}}
		mp_Free.f_TakeConst(Local); // W (not reported by d30e1c652e01): by reference to const
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not {{.*}}
		mp_Free.f_TakeTwin(Local); // W (not reported by d30e1c652e01): with a const twin
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not {{.*}}
		CEntry Arr[2];
		mp_Free.f_TakeRaw(Arr); // W (not reported by d30e1c652e01): an array of entries
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not {{.*}}
		CPlainKey Key;
		mp_Free.f_TakeKey(Key); // C a plain key
		mp_Free.f_TakeNumber(1); // C
	}
	DMibActorEntries(Destroy) TCLinkedList<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) NC::TCList<CEntry> mp_Free;
};
