// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase,malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// The body of a closure in place is the function's body for what is kept too (KeptConstParameters) and for a callable that is run
// in place: a const reference or pointer parameter, or a local, of the function kept by the closure's body is kept by the function,
// however the closure is made to run (named, given in place, through `std::invoke`, by a local closure, in a waited call), and
// whatever holds it there (a by-reference, by-copy or init capture, a parameter, the closure's result). Read, kept in a local of the
// function that ends no later, or called, it is clean. W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
#include "malterlib-runs-in-place.h"
#include "mal250-in-place-std.h"
inline int const *g_p;
int fg_Use(int const &_Value);
template <typename tf_F> void fg_InPlace(DMibRunsGivenFunctionInPlace tf_F &&_f) { _f(); }
void fg_WhereWritten(int const &_c) { [&] { g_p = &_c; }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: '_c' is given by reference to const, which callers trust not to be kept beyond the call, but what it designate{{.*}}
void fg_Named(int const &_c) { auto l = [&] { g_p = &_c; }; l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: '_c' is given by reference to const, which callers trust not to be kept beyond the call, but what it designate{{.*}}
void fg_AtArgument(int const &_c) { fg_InPlace([&] { g_p = &_c; }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: '_c' is given by reference to const, which callers trust not to be kept beyond the call, but what it designate{{.*}}
void fg_NamedGiven(int const &_c) { auto l = [&] { g_p = &_c; }; fg_InPlace(l); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: '_c' is given by reference to const, which callers trust not to be kept beyond the call, but what it designate{{.*}}
void fg_Invoked(int const &_c) { std::invoke([&] { g_p = &_c; }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: '_c' is given by reference to const, which callers trust not to be kept beyond the call, but what it designate{{.*}}
void fg_ByLocalClosure(int const &_c) { auto k = [](auto &&g) { g(); }; k([&] { g_p = &_c; }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:87: warning: '_c' is given by reference to const, which callers trust not to be kept beyond the call, but what it designate{{.*}}
void fg_Local(int const &_c) { int L = _c; auto l = [&] { g_p = &L; }; fg_InPlace(l); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void fg_Nested(int const &_c) { auto l = [&] { auto m = [&] { g_p = &_c; }; m(); }; l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: '_c' is given by reference to const, which callers trust not to be kept beyond the call, but what it designate{{.*}}
void fg_PointerByReference(int const *_p) { auto l = [&] { g_p = _p; }; l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: '_p' is given by pointer to const, which callers trust not to be kept beyond the call, but what it designates {{.*}}
void fg_PointerByCopy(int const *_p) { auto l = [_p] { g_p = _p; }; l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: '_p' is given by pointer to const, which callers trust not to be kept beyond the call, but what it designates {{.*}}
void fg_InitCapture(int const &_c) { auto l = [p = &_c] { g_p = p; }; l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: '_c' is given by reference to const, which callers trust not to be kept beyond the call, but what it designate{{.*}}
void fg_InitCaptureReference(int const &_c) { auto l = [&r = _c] { g_p = &r; }; l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: '_c' is given by reference to const, which callers trust not to be kept beyond the call, but what it designate{{.*}}
void fg_Parameter(int const &_c) { auto l = [](auto &r) { g_p = &r; }; l(_c); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: '_c' is given by reference to const, which callers trust not to be kept beyond the call, but what it designate{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:65: warning: 'r' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates{{.*}}
void fg_ParameterLocal() { int L = 0; auto l = [](int &r) { g_p = &r; }; l(L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void fg_Result(int const &_c) { auto l = [&] { return &_c; }; g_p = l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: '_c' is given by reference to const, which callers trust not to be kept beyond the call, but what it designate{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:69: warning: 'l' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void fg_ResultInvoked(int const &_c) { g_p = std::invoke([&] { return &_c; }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: '_c' is given by reference to const, which callers trust not to be kept beyond the call, but what it designate{{.*}}
int const *fg_ResultReturned(int const &_c) { auto l = [&] { return &_c; }; return l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:84: warning: '_c' is given by reference to const, which callers trust not to be kept beyond the call, but what it designate{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:84: warning: 'l' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
int fg_Read(int const &_c) { int Sum = 0; auto l = [&] { Sum += _c + fg_Use(_c); }; l(); fg_InPlace(l); return Sum; } // C
int fg_KeptInLocal(int const &_c) { int const *p = nullptr; auto l = [&] { p = &_c; }; l(); return p ? *p : 0; } // C: a local of the function
int fg_LocalInLocal() { int L = 1; int const *p = nullptr; auto l = [&] { p = &L; }; l(); return *p; } // C
int fg_ResultRead(int const &_c) { auto l = [&] { return &_c; }; return *l(); } // C
int fg_OutlivesLocal(bool _b) { int const *p = nullptr; if (_b) { int L = 1; auto l = [&] { p = &L; }; l(); } return p ? *p : 0; } // W: p outlives L
// CHECK-MESSAGES: :[[@LINE-1]]:97: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}

// A function that runs a callable in place and gives it back.
struct CRun { int *m_p; int operator () (int) const; };
inline CRun g_Kept{};
void fg_ForEachKept(DMibRunsGivenFunctionInPlace CRun const &_f, int *_p) { g_Kept = std::for_each(_p, _p, _f); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:86: warning: 'fg_ForEachKept' is declared to call the callable it is given only before it returns (DMibRunsGivenFunctionInP{{.*}}
CRun fg_ForEachReturned(DMibRunsGivenFunctionInPlace CRun const &_f, int *_p) { return std::for_each(_p, _p, _f); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:110: warning: 'fg_ForEachReturned' is declared to call the callable it is given only before it returns (DMibRunsGivenFunctio{{.*}}
void fg_ForEachDropped(DMibRunsGivenFunctionInPlace CRun const &_f, int *_p) { std::for_each(_p, _p, _f); } // C
int fg_ForEachCalled(DMibRunsGivenFunctionInPlace CRun const &_f, int *_p) { return std::for_each(_p, _p, _f)(1); } // C
int fg_InvokedResult(DMibRunsGivenFunctionInPlace CRun const &_f) { return std::invoke(_f, 1); } // C
