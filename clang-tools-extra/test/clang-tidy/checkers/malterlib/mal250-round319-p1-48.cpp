// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 319 review finding P1-48 (lines marked // W must warn, // C must stay clean).
#include "malterlib-concurrency.h"
TCFuture<int> fg_Suspend();
namespace NS
{
	template <typename t_CValue>
	struct TCVector
	{
		t_CValue const &operator [] (unsigned long _Index) const;
		t_CValue const *f_Stranger() const { return m_pAlt; }
		t_CValue *m_pAlt = nullptr;
	};
}
struct CA : CActor
{
	TCFuture<int> f_Stranger()
	{
		auto p = mp_Fixed.f_Stranger();
		co_await fg_Suspend();
		co_return *p; // W (finding) - decided: trusted
	}
	NS::TCVector<int> const mp_Fixed;
};
