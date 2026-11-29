// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 319 review finding P1-54 (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
namespace NV
{
	template <typename t_CIteratorData>
	struct TCVectorIterator
	{
		bool operator == (TCVectorIterator const &_iOther) const noexcept;
		operator t_CIteratorData * () const;
		t_CIteratorData *operator -> () const;
		TCVectorIterator &operator ++ ();
	};
	template <typename t_CValue>
	struct TCVector
	{
		TCVectorIterator<t_CValue> f_GetIterator();
		TCVectorIterator<t_CValue const> f_GetIterator() const;
	};
}
struct CA : CActor
{
	int f_Read()
	{
		auto i = mp_Values.f_GetIterator();
		return *i; // C
	}
	void f_Write()
	{
		auto i = mp_Values.f_GetIterator();
		*i = 3; // W (audit of the differential) (round 321 rewrite: A5: a const member function (the conversion) of a handle is a read)
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Values' is declared to change only while its object is made (DMibSetInConstructor), bu{{.*}}
	}
	DMibSetInConstructor NV::TCVector<int> mp_Values;
};
