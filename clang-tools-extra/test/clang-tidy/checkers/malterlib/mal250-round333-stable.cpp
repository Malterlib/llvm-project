// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 333, stable findings 1 and 2: a materialized temporary is never a
// stable place unless the reference being initialized extends it; the
// credit resolves names by the one function and reads no callee body (lines
// marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
using NMib::fg_Move;
using NMib::NContainer::TCMap;
TCFuture<int> fg_Suspend();
struct CIterator
{
	int const *m_pAt = nullptr;
	int const &operator * () const;
	CIterator &operator ++ ();
};
CIterator const &fg_Ref(DMibReturnsPart() CIterator const &_It);
namespace NR333
{
	template <typename T> struct TCVector { T &operator [] (int); T const &operator [] (int) const; };
	template <typename T> struct TCBuffer { DMibReturnsPart() CIterator f_GetIterator() const; };
}
struct CApp : CPhaseActor
{
	TCFuture<int> f_Moved()
	{
		CIterator &&rIt = fg_Move(mp_Fixed.f_GetIterator());
		co_await fg_Suspend();
		co_return *rIt; // W (not reported by d4c2d57ed50d)
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'rIt' refers into the data of the actor and is used after{{.*}}
	}
	TCFuture<int> f_MovedPlain()
	{
		CIterator &&rIt = fg_Move(mp_Plain.f_GetIterator());
		co_await fg_Suspend();
		co_return *rIt; // W
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'rIt' refers into the data of the actor and is used after{{.*}}
	}
	TCFuture<int> f_Part()
	{
		CIterator const &rIt = fg_Ref(mp_Fixed.f_GetIterator());
		co_await fg_Suspend();
		co_return *rIt; // W (not reported by d4c2d57ed50d)
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'rIt' refers into the data of the actor and is used after{{.*}}
	}
	TCFuture<int> f_Extended()
	{
		CIterator &&rIt = mp_Fixed.f_GetIterator();
		co_await fg_Suspend();
		co_return *rIt; // C extended
	}
	int const &f_Pick(int const &_A, bool _b)
	{
		if (_b)
			return _A;
		return mp_Map[1];
	}
	TCFuture<int> f_BodyRead(bool _b)
	{
		int const &rFixed = mp_Kept[0];
		co_return co_await [this, &r = f_Pick(rFixed, _b)]() -> TCFuture<int>
			{
				int const *p = &r;
				co_await fg_Suspend();
				co_return *p; // W (not reported by d4c2d57ed50d)
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'p' refers into the data of the actor and is used after{{.*}}
			}();
	}
	DMibSetInConstructor NR333::TCBuffer<int> mp_Fixed;
	DMibSetInConstructor NR333::TCVector<int> mp_Kept;
	TCMap<int, int> mp_Map;
	NR333::TCBuffer<int> mp_Plain;
};
