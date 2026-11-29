// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 352, stable-members finding 1: a callee that runs after the call
// returns keeps what it is given: an actor call, whatever the target's
// parameter says, and one whose declared result is a future (a coroutine
// type): a non-const view of M given to one leaves, in a constructor too,
// whether or not the result is kept; a const view and a by-value copy stay
// clean (lines marked // W must warn, // C must stay clean).
#include "malterlib-concurrency.h"
namespace NR352 { template <typename T> struct TCVector { TCVector(); TCVector(TCVector const &); T &operator [] (int); T const &operator [] (int) const; void f_Clear(); }; }
using CVector = NR352::TCVector<int>;
TCFuture<void> fg_ClearLater(CVector *_pValues);
TCFuture<void> fg_ReadLater(CVector const *_pValues);
TCFuture<void> fg_CopyLater(CVector _Values);
struct COther : CActor
{
	TCFuture<void> f_Write(CVector *_pValues);
	TCFuture<void> f_Read(CVector const *_pValues);
};
struct CApp : CActor
{
	CApp(TCActor<COther> const &_Other)
	{
		_Other(&COther::f_Write, &mp_Fixed); // W (not reported by d30e1c652e01): an actor call runs after the constructor
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in {{.*}}
		fg_ClearLater(&mp_Fixed); // W (not reported by d30e1c652e01): a coroutine, its future discarded
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in {{.*}}
		_Other(&COther::f_Read, static_cast<CVector const *>(&mp_Fixed)); // C a const view
		fg_ReadLater(&mp_Fixed); // C a const view
		fg_CopyLater(mp_Fixed); // C a copy
	}
	void f_Later(TCActor<COther> const &_Other)
	{
		_Other(&COther::f_Write, &mp_Fixed); // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in {{.*}}
		fg_ClearLater(&mp_Fixed); // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in {{.*}}
	}
	DMibSetInConstructor CVector mp_Fixed;
};
