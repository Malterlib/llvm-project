// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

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
TCFuture<int> f_1() { CD L; co_await CKeepAwaiter(L); co_return 1; } // C [7.5.5] a temporary of the expression
TCFuture<int> f_2() { CD L; CKeepAwaiter Awaiter(L); co_await Awaiter; co_return 1; } // C [7.5.5] a local declared after it
TCFuture<int> f_3() { CD L; co_await fg_Wait(L); co_return 1; } // C [7.5.5]
TCFuture<int> f_21() { CD L; g_pAwaiter = new CKeepAwaiter(L); co_await *g_pAwaiter; co_return 1; } // W [7.5.5]
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); k{{.*}}
CKeepAwaiter f_23() { CD L; return fg_Wait(L); } // W [7.5.5] returned
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'L' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or DMibForwardsArgument{{.*}}
