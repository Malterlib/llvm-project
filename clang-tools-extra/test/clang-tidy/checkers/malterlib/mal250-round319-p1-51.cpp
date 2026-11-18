// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 319 review finding P1-51 (lines marked // W must warn, // C must stay clean).
#include "malterlib-concurrency.h"
TCFuture<int> fg_Suspend();
namespace NS
{
	template <typename t_CValue>
	struct TCVector
	{
		t_CValue const *f_CData(this TCVector const &_Self);
		t_CValue const &operator [] (this TCVector const &_Self, unsigned long _Index);
		t_CValue const *f_Data() const;
		t_CValue *m_pData = nullptr;
	};
}
struct CA : CActor
{
	TCFuture<int> f_Explicit()
	{
		auto p = mp_Fixed.f_CData();
		co_await fg_Suspend();
		co_return *p; // C
	}
	TCFuture<int> f_ExplicitSubscript()
	{
		auto const &r = mp_Fixed[0];
		co_await fg_Suspend();
		co_return r; // C
	}
	TCFuture<int> f_Implicit()
	{
		auto p = mp_Fixed.f_Data();
		co_await fg_Suspend();
		co_return *p; // C control
	}
	NS::TCVector<int> const mp_Fixed;
};
