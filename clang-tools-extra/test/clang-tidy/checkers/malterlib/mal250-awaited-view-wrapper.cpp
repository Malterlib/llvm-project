// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// A closure given to a parameter declared DMibRunsGivenFunctionBeforeCompletion of a call whose result is awaited in the
// full expression where the closure is made doesn't leave. The result awaited THROUGH a member function declared to give
// back a view of its object (DMibReturnsPart(), the object form: `.f_Wrap()`, body `return {this};`) is that call awaited:
// the wrapper is a view of the future. The wrapper's `operator co_await` makes a new awaiter that holds what the wrapper
// points to (the future, moved in): DMibReturnsReachable() on it is verified clean when the awaiter's constructor
// DECLARES that it keeps that argument (DMibKeepsArgument): a declaration, no body. W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
using namespace NMib::NConcurrency;
struct CFutureM;
template <typename t_CType>
struct TCAwaiterM
{
	TCAwaiterM(DMibKeepsArgument t_CType &&_Value, int) : m_Value(static_cast<t_CType &&>(_Value)) {}
	bool await_ready() noexcept;
	void await_suspend(std::coroutine_handle<>) noexcept;
	DMibReturnsPart() int &await_resume() noexcept { return m_Result; }
	t_CType m_Value;
	int m_Result = 0;
};
struct CWrapperM
{
	CFutureM *m_pWrapped = nullptr;
	DMibReturnsReachable() TCAwaiterM<CFutureM> operator co_await () &&;
};
struct CFutureM
{
	CFutureM(CFutureM &&_Other) noexcept;
	CFutureM();
	DMibReturnsPart() CWrapperM f_Wrap() && { return {this}; } // C: a view of its object, verified
	CWrapperM f_WrapUndeclared() && { return {this}; }
	DMibReturnsReachable() TCAwaiterM<CFutureM> operator co_await () &&;
};
DMibReturnsReachable() inline TCAwaiterM<CFutureM> CWrapperM::operator co_await () && { return TCAwaiterM<CFutureM>(static_cast<CFutureM &&>(*m_pWrapped), {}); } // C: the awaiter keeps what it is made of, by its constructor's declaration
template <typename tf_FFunction> CFutureM fg_CallM(DMibRunsGivenFunctionBeforeCompletion tf_FFunction &&_fFunction) { _fFunction(); return CFutureM(); }
CFutureM fg_Other();
TCFuture<int> w1(int const &_p) { int Local = 0; co_await fg_CallM([&] { (void)(Local + _p); }); co_return 0; } // C awaited directly
TCFuture<int> w2(int const &_p) { int Local = 0; co_await fg_CallM([&] { (void)(Local + _p); }).f_Wrap(); co_return 0; } // C awaited through the declared view
TCFuture<int> w3(int const &_p) { int Local = 0; auto Wrapper = fg_CallM([&] { (void)(Local + _p); }).f_Wrap(); co_await static_cast<CWrapperM &&>(Wrapper); co_return 0; } // W the wrapper stored, awaited in a later statement
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'Wrapper'{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:75: warning: 'Local' ends with its scope, but a view of it{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:75: warning: '_p' is given by reference to const{{.*}}
TCFuture<int> w4(int const &_p) { int Local = 0; co_await fg_CallM([&] { (void)(Local + _p); }).f_WrapUndeclared(); co_return 0; } // W a member not declared
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'Local' ends with its scope, but a view of it{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:69: warning: '_p' is given by reference to const{{.*}}
TCFuture<int> w5(int const &_p) { int Local = 0; fg_CallM([&] { (void)(Local + _p); }); co_await fg_Other().f_Wrap(); co_return 0; } // W the wrapper of ANOTHER future awaited
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 'Local' ends with its scope, but a view of it{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:60: warning: '_p' is given by reference to const{{.*}}
