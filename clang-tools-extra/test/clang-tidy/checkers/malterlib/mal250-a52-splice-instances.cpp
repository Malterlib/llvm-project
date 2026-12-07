// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: dump}}" %s -- -std=c++23 -I %S/Inputs 2>/dev/null | FileCheck %s
// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: count}}" %s -- -std=c++23 -I %S/Inputs 2>/dev/null | FileCheck %s --check-prefix=COUNT

// Code lowered more than once in one root (the third lowering review's H): a resume callback is spliced at its
// registration's `co_await` and again before the `await_resume` of every later suspension where its guard is alive.
// The lowering's state about a statement or a declaration of such code was kept once for all copies: each copy's
// exception went to the LAST copy's handler, which went on after the last suspension (fg_H1); a static local's
// initializer was lowered again, outside its run-once guard, in each later copy (fg_H2); a local of the callback was
// the first copy's object in every copy, so a later copy's exception into a `try` around its suspension didn't
// unwind it (fg_H3); a temporary a reference extends was ended again by each later copy (fg_H4). Each copy is a splice
// instance of its own now (CContext::Instance, LOWERING.md §5.13), and that state is kept per instance; the verifier
// (COUNT) finds nothing.
namespace std {
template <class P = void> struct coroutine_handle {
  static coroutine_handle from_address(void *) noexcept;
  template <class O> coroutine_handle(coroutine_handle<O>) noexcept;
  coroutine_handle() noexcept;
};
template <class R, class... A> struct coroutine_traits {
  using promise_type = typename R::promise_type;
};
struct suspend_never {
  bool await_ready() const noexcept { return true; }
  void await_suspend(coroutine_handle<>) const noexcept {}
  void await_resume() const noexcept {}
};
} // namespace std
struct CExceptionPointer {};
struct CCoroutineOnResumeScope {
  ~CCoroutineOnResumeScope();
};
namespace NMib::NConcurrency {
struct CFutureCoroutineContext {
  void unhandled_exception();
  std::suspend_never initial_suspend() noexcept;
  std::suspend_never final_suspend() noexcept;
};
template <class T> struct TCFutureAwaiter {
  bool await_ready() noexcept;
  void await_suspend(std::coroutine_handle<>) noexcept;
  T await_resume();
};
struct COnResumeAwaiter {
  bool await_ready() noexcept;
  bool await_suspend(std::coroutine_handle<>) noexcept;
  CCoroutineOnResumeScope await_resume();
};
template <class F> COnResumeAwaiter fg_OnResume(F &&_fCallback) { return {}; }
template <class T> struct TCFuture {
  struct promise_type : CFutureCoroutineContext {
    TCFuture get_return_object();
    void return_value(T);
  };
  TCFutureAwaiter<T> operator co_await();
};
} // namespace NMib::NConcurrency
using namespace NMib::NConcurrency;
TCFuture<int> fg_Work();
struct CGuard { CGuard(); ~CGuard(); };
struct CTemp { ~CTemp(); int m_i; };
CTemp fg_Make();
int fg_Init();
void fg_Use(int);
void fg_Check();
void fg_Handled();
TCFuture<int> fg_H1(int _Key) {
  auto OnResume = co_await fg_OnResume([&]() -> CExceptionPointer {
    try {
      fg_Check();
    } catch (...) {
      fg_Handled();
    }
    return {};
  });
  co_await fg_Work();
  co_await fg_Work();
  co_return _Key;
}
TCFuture<int> fg_H2(int _Key) {
  auto OnResume = co_await fg_OnResume([&]() -> CExceptionPointer {
    static int s_Value = fg_Init();
    fg_Use(s_Value);
    return {};
  });
  co_await fg_Work();
  co_await fg_Work();
  co_return _Key;
}
TCFuture<int> fg_H3(int _Key) {
  auto OnResume = co_await fg_OnResume([&]() -> CExceptionPointer {
    CGuard Guard;
    fg_Check();
    return {};
  });
  try {
    co_await fg_Work();
  } catch (...) {
    fg_Handled();
  }
  co_return _Key;
}
TCFuture<int> fg_H4(int _Key) {
  auto OnResume = co_await fg_OnResume([&]() -> CExceptionPointer {
    CTemp const &Temp = fg_Make();
    fg_Use(Temp.m_i);
    return {};
  });
  co_await fg_Work();
  co_await fg_Work();
  co_return _Key;
}

// fg_H1: each copy's exception goes to its own copy's handler.
// CHECK-LABEL: root fg_H1 function
// CHECK: call direct fg_Check throws {{.*}} ctx [[C1:[0-9]+]]{{$}}
// CHECK-NOT: fg_Check
// CHECK: dispatch -> B{{[0-9]+}}{{$}}
// CHECK-NEXT: {{^}} B{{[0-9]+}}{{$}}
// CHECK-NEXT: call direct fg_Handled throws {{.*}} ctx [[C1]]{{$}}
// CHECK: call direct fg_Check throws {{.*}} ctx [[C2:[0-9]+]]{{$}}
// CHECK-NOT: fg_Check
// CHECK: dispatch -> B{{[0-9]+}}{{$}}
// CHECK-NEXT: {{^}} B{{[0-9]+}}{{$}}
// CHECK-NEXT: call direct fg_Handled throws {{.*}} ctx [[C2]]{{$}}
// CHECK: call direct fg_Check throws {{.*}} ctx [[C3:[0-9]+]]{{$}}
// CHECK-NOT: fg_Check
// CHECK: dispatch -> B{{[0-9]+}}{{$}}
// CHECK-NEXT: {{^}} B{{[0-9]+}}{{$}}
// CHECK-NEXT: call direct fg_Handled throws {{.*}} ctx [[C3]]{{$}}
// CHECK-NOT: fg_Handled
// CHECK: root fg_H1(int)::(lambda)
// fg_H2: in every copy the initializer runs once, inside its guard, and nowhere else.
// CHECK-LABEL: root fg_H2 function
// CHECK-NOT: fg_Init
// CHECK: once Global(s_Value) -> B{{[0-9]+}} B{{[0-9]+}}{{$}}
// CHECK-NEXT: {{^}} B{{[0-9]+}}{{$}}
// CHECK-NEXT: call direct fg_Init throws
// CHECK-NOT: fg_Init
// CHECK: once Global(s_Value) -> B{{[0-9]+}} B{{[0-9]+}}{{$}}
// CHECK-NEXT: {{^}} B{{[0-9]+}}{{$}}
// CHECK-NEXT: call direct fg_Init throws
// CHECK-NOT: fg_Init
// CHECK: once Global(s_Value) -> B{{[0-9]+}} B{{[0-9]+}}{{$}}
// CHECK-NEXT: {{^}} B{{[0-9]+}}{{$}}
// CHECK-NEXT: call direct fg_Init throws
// CHECK-NOT: fg_Init
// CHECK: root fg_H2(int)::(lambda)
// fg_H3: each copy ends its own Guard; the second copy's exception, into the `try` around its suspension, unwinds it.
// CHECK-LABEL: root fg_H3 function
// CHECK: decl Local(Guard) {{.*}} ctx [[G1:[0-9]+]]{{$}}
// CHECK: ends [Local(Guard) CGuard::~CGuard] {{.*}} ctx [[G1]]{{$}}
// CHECK: decl Local(Guard) {{.*}} ctx [[G2:[0-9]+]]{{$}}
// CHECK: ends [Local(Guard) CGuard::~CGuard] {{.*}} ctx [[G2]]{{$}}
// CHECK: unwound [Local(Guard), {{.*}} ctx [[G2]]{{$}}
// CHECK: dispatch -> B{{[0-9]+}}{{$}}
// fg_H4: each copy ends only its own extended temporary.
// CHECK-LABEL: root fg_H4 function
// CHECK: ends [Local(Temp), Temporary#{{[0-9]+}}(MaterializeTemporaryExpr) CTemp::~CTemp] {{.*}} ctx [[T1:[0-9]+]]{{$}}
// CHECK: ends [Local(Temp), Temporary#{{[0-9]+}}(MaterializeTemporaryExpr) CTemp::~CTemp] {{.*}} ctx [[T2:[0-9]+]]{{$}}
// CHECK: ends [Local(Temp), Temporary#{{[0-9]+}}(MaterializeTemporaryExpr) CTemp::~CTemp] {{.*}} ctx [[T3:[0-9]+]]{{$}}

// COUNT: lowering-verify-roots
// COUNT-NOT: lowering-verify{{ |-at }}
