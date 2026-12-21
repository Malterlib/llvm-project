// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/../Inputs

// An awaiter that keeps a view of a local is a holder like any other, by its constructor's declaration (R56, B12).
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
struct CD { int m_V = 0; };
struct CKeepAwaiter
{
	CKeepAwaiter(DMibKeepsArgument CD const &_D);
	CKeepAwaiter(CKeepAwaiter const &);
	CKeepAwaiter &operator = (CKeepAwaiter const &);
	bool await_ready() const noexcept;
	void await_suspend(std::coroutine_handle<>) const noexcept;
	int await_resume() const noexcept;
	CD const *m_p;
};
inline CD g_D;
inline CKeepAwaiter *g_pAwaiter = nullptr;
CKeepAwaiter fg_Wait(DMibReturnsPart() CD const &_D);
TCFuture<int> f_22() { CKeepAwaiter Awaiter(g_D); { CD L; Awaiter = CKeepAwaiter(L); } co_await Awaiter; co_return 1; } // W [7.5.5] read after L ended
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}'L'{{.*}}
TCFuture<int> f_24() { CD L; static CKeepAwaiter s_Awaiter(L); co_await s_Awaiter; co_return 1; } // W [7.5.5]
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}'L'{{.*}}
