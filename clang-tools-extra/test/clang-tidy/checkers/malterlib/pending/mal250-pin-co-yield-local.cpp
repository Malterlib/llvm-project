// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/../Inputs

// What refers to a local and is given by co_yield can be read after the local ended: reported, as a co_return (R56, B11).
#include "malterlib-actor-phase.h"
struct CD { int m_V = 0; };
inline constexpr CD gc_D;
struct CView { CD const *m_p = nullptr; };
template <typename t_CValue> struct TCGenerator
{
	struct promise_type
	{
		TCGenerator get_return_object();
		std::suspend_always initial_suspend();
		std::suspend_always final_suspend() noexcept;
		std::suspend_always yield_value(t_CValue _Value);
		void return_void();
		void unhandled_exception();
	};
};
TCGenerator<CD const *> f_21() { CD L; co_yield &L; } // W [7.5.1]
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}'L'{{.*}}
TCGenerator<CView> f_22() { CD L; co_yield CView{&L}; } // W [7.5.1] what holds a view of it
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}'L'{{.*}}
TCGenerator<CD const *> f_23(CD _D) { co_yield &_D; } // W [7.5.1] a parameter by value
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}'_D'{{.*}}
TCGenerator<CD const *> f_24() { for (int i = 0; i < 2; ++i) { CD L; co_yield &L; } } // W [7.5.1]
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}'L'{{.*}}
