// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: points}}" %s -- -std=c++23 -I %S/Inputs 2>/dev/null | FileCheck %s
// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: cells}}" %s -- -std=c++23 -I %S/Inputs 2>/dev/null | FileCheck %s --check-prefix=CELLS
// Resume registrations (CONTRACTS.md §1.C.5): a callback written at
// `fg_OnResume` is spliced at its own `co_await` and before the
// `await_resume` of every later suspension where its guard is alive on every
// way; a local it re-assigns stays EXACT and is fresh after each resume.
// The second review of the model, §4.3 to §4.5.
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
struct CEntry {
  int m_Value;
};
struct CCoroutineOnResumeScope {
  ~CCoroutineOnResumeScope();
};
// The framework's shapes, by their qualified names: the promise registers
// the callbacks, the future's awaiter resumes through its handlers, another
// awaiter doesn't.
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
template <class T> struct TCOtherAwaiter {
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
template <class T> struct TCOther {
  TCOtherAwaiter<T> operator co_await();
};
// A promise whose `return_value` takes its argument by reference.
template <class T> struct TCRefFuture {
  struct promise_type : CFutureCoroutineContext {
    TCRefFuture get_return_object();
    template <class U> void return_value(U &&_Value);
  };
};
} // namespace NMib::NConcurrency
using namespace NMib::NConcurrency;
TCFuture<CEntry *> fg_GetEntry();
TCOther<int> fg_Other();
TCFuture<int> fg_Work();
CEntry *fg_Lookup(int _Key);

// The registration re-looks the entry up at every resume: EXACT, fresh.
TCFuture<int> fg_ReLookup(int _Key) {
  CEntry *pEntry = fg_Lookup(_Key);
  auto OnResume = co_await fg_OnResume([&]() -> CExceptionPointer {
    pEntry = fg_Lookup(_Key);
    return {};
  });
  "flow-point: registered";
// CHECK-LABEL: {{^}}point registered @
// CHECK-NEXT: Local(_Key') = {} stale
// CHECK-NEXT: Local(_Key) = {uninit} stale
// CHECK-NEXT: Local(pEntry) = {unknown@{{[0-9]+:[0-9]+}}}
// CHECK-NOT: {{^  [^ ]}}
  co_await fg_Work();
  "flow-point: after-future";
// CHECK-LABEL: {{^}}point after-future @
// CHECK-NEXT: Local(_Key') = {} stale
// CHECK-NEXT: Local(_Key) = {uninit} stale
// CHECK-NEXT: Local(pEntry) = {unknown@{{[0-9]+:[0-9]+}}}
// CHECK-NOT: {{^  [^ ]}}
  co_return pEntry->m_Value;
}

// P5: an assignment's right side is awaited first; the callback runs before
// `await_resume`, so the entry is the awaited one.
TCFuture<int> fg_AssignAwaited(int _Key) {
  CEntry *pEntry = fg_Lookup(_Key);
  auto OnResume = co_await fg_OnResume([&]() -> CExceptionPointer {
    pEntry = fg_Lookup(_Key);
    return {};
  });
  pEntry = co_await fg_GetEntry();
  "flow-point: assigned-after";
// CHECK-LABEL: {{^}}point assigned-after @
// CHECK-NEXT: Local(_Key') = {} stale
// CHECK-NEXT: Local(_Key) = {uninit} stale
// CHECK-NEXT: Local(pEntry) = {Temporary#9(MaterializeTemporaryExpr), unknown@{{[0-9]+:[0-9]+}}}
// CHECK-NOT: {{^  [^ ]}}
  co_return pEntry->m_Value;
}

// P6: a by-copy capture is read once, at the registration.
TCFuture<int> fg_ByCopy(int _Key) {
  CEntry *pEntry = fg_Lookup(_Key);
  CEntry *pSaved = pEntry;
  auto OnResume = co_await fg_OnResume([&, pSaved]() -> CExceptionPointer {
    pEntry = pSaved;
    return {};
  });
  pSaved = nullptr;
  co_await fg_Work();
  "flow-point: by-copy";
// CHECK-LABEL: {{^}}point by-copy @
// CHECK-NEXT: Local(_Key') = {} stale
// CHECK-NEXT: Local(_Key) = {uninit} stale
// CHECK-NEXT: Local(pEntry) = {unknown@{{[0-9]+:[0-9]+}}} stale
// CHECK-NEXT: Local(pSaved) = {null} stale
// CHECK-NOT: {{^  [^ ]}}
  co_return pEntry->m_Value;
}

// After an awaiter that doesn't resume through the promise's handlers: the
// spliced and the unspliced ways joined.
TCFuture<int> fg_OtherAwaiter(int _Key) {
  CEntry *pEntry = nullptr;
  auto OnResume = co_await fg_OnResume([&]() -> CExceptionPointer {
    pEntry = fg_Lookup(_Key);
    return {};
  });
  pEntry = nullptr;
  co_await fg_Other();
  "flow-point: other-awaiter";
// CHECK-LABEL: {{^}}point other-awaiter @
// CHECK-NEXT: Local(_Key') = {} stale
// CHECK-NEXT: Local(_Key) = {uninit} stale
// CHECK-NEXT: Local(pEntry) = {null, unknown@{{[0-9]+:[0-9]+}}} stale
// CHECK-NOT: {{^  [^ ]}}
  co_return 0;
}

// A guard used anywhere else is no registration: the callback is a closure
// that leaves, which takes what it captures by reference.
void fg_Keep(CCoroutineOnResumeScope &);
TCFuture<int> fg_GuardUsed(int _Key) {
  CEntry *pEntry = fg_Lookup(_Key);
  auto OnResume = co_await fg_OnResume([&]() -> CExceptionPointer {
    pEntry = fg_Lookup(_Key);
    return {};
  });
  fg_Keep(OnResume);
  co_await fg_Work();
  "flow-point: guard-used";
// CHECK-LABEL: {{^}}point guard-used @
// CHECK-NEXT: Local(_Key') open = {unknown(any)} stale
// CHECK-NEXT: Local(_Key) = {uninit} stale
// CHECK-NEXT: Local(pEntry) open = {unknown(any), unknown@{{[0-9]+:[0-9]+}}} stale
// CHECK-NOT: {{^  [^ ]}}
  co_return pEntry->m_Value;
}

// Finding 1 of the third review of the solver: alive is decided on the IR,
// so a suspension inside a variable's initializer, a `for` or `if`
// init-statement, a conditional or a logical operator is spliced as one in
// an expression statement is. Each point: the callback's target and the
// ready way's (a ready awaiter resumes without the handlers).
int g_Static;
thread_local int tl_Value;
int fg_Int();
TCFuture<int> fg_InInitializers() {
  int *p = &g_Static;
  auto G = co_await fg_OnResume([&]() -> CExceptionPointer {
    p = &tl_Value;
    return {};
  });
  p = &g_Static;
  int k = co_await fg_Work();
  "flow-point: declaration";
// CHECK-LABEL: {{^}}point declaration @
// CHECK-NEXT: Local(k) = {unknown@{{[0-9]+:[0-9]+}}}
// CHECK-NEXT: Local(p) = {Global(g_Static), ThreadLocal(tl_Value)}
// CHECK-NOT: {{^  [^ ]}}
  p = &g_Static;
  for (int i = co_await fg_Work(); i < 3; ++i) {
    "flow-point: for-init";
// CHECK-LABEL: {{^}}point for-init @
// CHECK-NEXT: Local(i) = {unknown@{{[0-9]+:[0-9]+}}}
// CHECK-NEXT: Local(k) = {unknown@{{[0-9]+:[0-9]+}}} stale
// CHECK-NEXT: Local(p) = {Global(g_Static), ThreadLocal(tl_Value)}
// CHECK-NOT: {{^  [^ ]}}
    break;
  }
  p = &g_Static;
  if (int j = co_await fg_Work(); j) {
    "flow-point: if-init";
// CHECK-LABEL: {{^}}point if-init @
// CHECK-NEXT: Local(i) = {uninit} stale
// CHECK-NEXT: Local(j) = {unknown@{{[0-9]+:[0-9]+}}}
// CHECK-NEXT: Local(k) = {unknown@{{[0-9]+:[0-9]+}}} stale
// CHECK-NEXT: Local(p) = {Global(g_Static), ThreadLocal(tl_Value)}
// CHECK-NOT: {{^  [^ ]}}
  }
  p = &g_Static;
  int r = fg_Int() ? co_await fg_Work() : 0;
  "flow-point: conditional";
// CHECK-LABEL: {{^}}point conditional @
// CHECK-NEXT: Local(i) = {uninit} stale
// CHECK-NEXT: Local(j) = {uninit} stale
// CHECK-NEXT: Local(k) = {unknown@{{[0-9]+:[0-9]+}}} stale
// CHECK-NEXT: Local(p) = {Global(g_Static), ThreadLocal(tl_Value)}
// CHECK-NEXT: Local(r) = {unknown@{{[0-9]+:[0-9]+}}}
// CHECK-NOT: {{^  [^ ]}}
  p = &g_Static;
  int s = fg_Int() && co_await fg_Work();
  "flow-point: logical";
// CHECK-LABEL: {{^}}point logical @
// CHECK-NEXT: Local(i) = {uninit} stale
// CHECK-NEXT: Local(j) = {uninit} stale
// CHECK-NEXT: Local(k) = {unknown@{{[0-9]+:[0-9]+}}} stale
// CHECK-NEXT: Local(p) = {Global(g_Static), ThreadLocal(tl_Value)}
// CHECK-NEXT: Local(r) = {unknown@{{[0-9]+:[0-9]+}}} stale
// CHECK-NEXT: Local(s) = {}
// CHECK-NOT: {{^  [^ ]}}
  p = &g_Static;
  fg_Int();
  "flow-point: statement-before";
// CHECK-LABEL: {{^}}point statement-before @
// CHECK-NEXT: Local(i) = {uninit} stale
// CHECK-NEXT: Local(j) = {uninit} stale
// CHECK-NEXT: Local(k) = {unknown@{{[0-9]+:[0-9]+}}} stale
// CHECK-NEXT: Local(p) = {Global(g_Static)}
// CHECK-NEXT: Local(r) = {unknown@{{[0-9]+:[0-9]+}}} stale
// CHECK-NEXT: Local(s) = {}
// CHECK-NOT: {{^  [^ ]}}
  co_await fg_Work();
  "flow-point: statement";
// CHECK-LABEL: {{^}}point statement @
// CHECK-NEXT: Local(i) = {uninit} stale
// CHECK-NEXT: Local(j) = {uninit} stale
// CHECK-NEXT: Local(k) = {unknown@{{[0-9]+:[0-9]+}}} stale
// CHECK-NEXT: Local(p) = {Global(g_Static), ThreadLocal(tl_Value)}
// CHECK-NEXT: Local(r) = {unknown@{{[0-9]+:[0-9]+}}} stale
// CHECK-NEXT: Local(s) = {} stale
// CHECK-NOT: {{^  [^ ]}}
  co_return k + r + s;
}

// A guard in a nested scope: spliced at a suspension in its scope, not
// after it.
TCFuture<int> fg_AliveOnSomeWays(int _Selector) {
  int *p = &g_Static;
  if (_Selector) {
    auto G = co_await fg_OnResume([&]() -> CExceptionPointer {
      p = &tl_Value;
      return {};
    });
    co_await fg_Work();
    "flow-point: alive-in-scope";
// CHECK-LABEL: {{^}}point alive-in-scope @
// CHECK-NEXT: Local(_Selector') = {} stale
// CHECK-NEXT: Local(_Selector) = {uninit} stale
// CHECK-NEXT: Local(p) = {ThreadLocal(tl_Value)}
// CHECK-NOT: {{^  [^ ]}}
  }
  co_await fg_Work();
  "flow-point: after-scope";
// CHECK-LABEL: {{^}}point after-scope @
// CHECK-NEXT: Local(_Selector') = {} stale
// CHECK-NEXT: Local(_Selector) = {uninit} stale
// CHECK-NEXT: Local(p) = {Global(g_Static), ThreadLocal(tl_Value)} stale
// CHECK-NOT: {{^  [^ ]}}
  co_return 0;
}

// Item 9 (b): a second registration's own `co_await` runs no earlier
// registration's callback (the framework resumes it at once): after it, p
// is what the second callback set, not the first's.
TCFuture<int> fg_TwoRegistrations() {
  int *p = &g_Static;
  auto G1 = co_await fg_OnResume([&]() -> CExceptionPointer {
    p = &tl_Value;
    return {};
  });
  p = &g_Static;
  auto G2 = co_await fg_OnResume([&]() -> CExceptionPointer {
    p = nullptr;
    return {};
  });
  "flow-point: after-second-registration";
// CHECK-LABEL: {{^}}point after-second-registration @
// CHECK-NEXT: Local(p) = {null}
// CHECK-NOT: {{^  [^ ]}}
  co_return 0;
}

// Finding 4: a `co_return`'s promise call takes its argument by reference;
// where its exception may go to a handler of the body, which names the
// argument again, the argument is taken (OPEN); where it leaves the body
// (to `unhandled_exception`), it isn't (row 8 (d)).
void fg_WriteThrough();
TCRefFuture<int *> fg_CoreturnInHandler() {
  int *x = &g_Static;
  try {
    co_return x;
  } catch (...) {
    fg_WriteThrough();
    int *y = x;
    "flow-point: coreturn-handler";
// CHECK-LABEL: {{^}}point coreturn-handler @
// CHECK-NEXT: Local(x) open = {Global(g_Static), unknown(any)} stale
// CHECK-NEXT: Local(y) = {Global(g_Static), unknown(any)} stale
// CHECK-NOT: {{^  [^ ]}}
  }
  co_return nullptr;
}
TCRefFuture<int *> fg_CoreturnLeavesBody() {
  int *x = &g_Static;
  co_return x;
}

// The pass: of each root, each cell-kind frame object EXACT or OPEN and what took it.
// CELLS-LABEL: {{^}}cells std::suspend_never::await_ready{{$}}
// CELLS-LABEL: {{^}}cells std::suspend_never::await_suspend{{$}}
// CELLS-LABEL: {{^}}cells std::suspend_never::await_resume{{$}}
// CELLS-LABEL: {{^}}cells NMib::NConcurrency::CFutureCoroutineContext::CFutureCoroutineContext{{$}}
// CELLS-LABEL: {{^}}cells NMib::NConcurrency::fg_OnResume{{$}}
// CELLS-LABEL: {{^}}cells NMib::NConcurrency::fg_OnResume{{$}}
// CELLS-LABEL: {{^}}cells NMib::NConcurrency::fg_OnResume{{$}}
// CELLS-LABEL: {{^}}cells NMib::NConcurrency::fg_OnResume{{$}}
// CELLS-LABEL: {{^}}cells NMib::NConcurrency::fg_OnResume{{$}}
// CELLS-LABEL: {{^}}cells NMib::NConcurrency::fg_OnResume{{$}}
// CELLS-LABEL: {{^}}cells NMib::NConcurrency::fg_OnResume{{$}}
// CELLS-LABEL: {{^}}cells NMib::NConcurrency::fg_OnResume{{$}}
// CELLS-LABEL: {{^}}cells NMib::NConcurrency::fg_OnResume{{$}}
// CELLS-LABEL: {{^}}cells NMib::NConcurrency::TCFuture<int>::promise_type::promise_type{{$}}
// CELLS-LABEL: {{^}}cells NMib::NConcurrency::TCRefFuture<int *>::promise_type::promise_type{{$}}
// CELLS-LABEL: {{^}}cells fg_ReLookup{{$}}
// CELLS-NEXT: {{^}}  Local(_Key) EXACT{{$}}
// CELLS-NEXT: {{^}}  Local(_Key') EXACT{{$}}
// CELLS-NEXT: {{^}}  Temporary#1(MaterializeTemporaryExpr) OPEN by 8 call result object (C2): call @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-NEXT: {{^}}  Local(pEntry) EXACT{{$}}
// CELLS-NEXT: {{^}}  Temporary#4(MaterializeTemporaryExpr) EXACT{{$}}
// CELLS-NEXT: {{^}}  Temporary#5(MaterializeTemporaryExpr) OPEN by 8 call result object (C2): call @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-NEXT: {{^}}  Temporary#8(MaterializeTemporaryExpr) OPEN by 8 call result object (C2): call @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-NEXT: {{^}}  Temporary#9(MaterializeTemporaryExpr) OPEN by 8 call result object (C2): call @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-NEXT: {{^}}  Temporary#12(MaterializeTemporaryExpr) OPEN by 8 call result object (C2): call @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-LABEL: {{^}}cells fg_ReLookup(int)::(lambda)::operator(){{$}}
// CELLS-LABEL: {{^}}cells fg_AssignAwaited{{$}}
// CELLS-NEXT: {{^}}  Local(_Key) EXACT{{$}}
// CELLS-NEXT: {{^}}  Local(_Key') EXACT{{$}}
// CELLS-NEXT: {{^}}  Temporary#1(MaterializeTemporaryExpr) OPEN by 8 call result object (C2): call @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-NEXT: {{^}}  Local(pEntry) EXACT{{$}}
// CELLS-NEXT: {{^}}  Temporary#4(MaterializeTemporaryExpr) EXACT{{$}}
// CELLS-NEXT: {{^}}  Temporary#5(MaterializeTemporaryExpr) OPEN by 8 call result object (C2): call @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-NEXT: {{^}}  Temporary#8(MaterializeTemporaryExpr) OPEN by 8 call result object (C2): call @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-NEXT: {{^}}  Temporary#9(MaterializeTemporaryExpr) OPEN by 8 call result object (C2): call @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-NEXT: {{^}}  Temporary#12(MaterializeTemporaryExpr) OPEN by 8 call result object (C2): call @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-LABEL: {{^}}cells fg_AssignAwaited(int)::(lambda)::operator(){{$}}
// CELLS-LABEL: {{^}}cells fg_ByCopy{{$}}
// CELLS-NEXT: {{^}}  Local(_Key) EXACT{{$}}
// CELLS-NEXT: {{^}}  Local(_Key') EXACT{{$}}
// CELLS-NEXT: {{^}}  Temporary#1(MaterializeTemporaryExpr) OPEN by 8 call result object (C2): call @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-NEXT: {{^}}  Local(pEntry) EXACT{{$}}
// CELLS-NEXT: {{^}}  Local(pSaved) EXACT{{$}}
// CELLS-NEXT: {{^}}  Temporary#4(MaterializeTemporaryExpr) EXACT{{$}}
// CELLS-NEXT: {{^}}  Temporary#5(MaterializeTemporaryExpr) OPEN by 8 call result object (C2): call @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-NEXT: {{^}}  Temporary#8(MaterializeTemporaryExpr) OPEN by 8 call result object (C2): call @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-NEXT: {{^}}  Temporary#9(MaterializeTemporaryExpr) OPEN by 8 call result object (C2): call @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-NEXT: {{^}}  Temporary#12(MaterializeTemporaryExpr) OPEN by 8 call result object (C2): call @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-LABEL: {{^}}cells fg_ByCopy(int)::(lambda)::operator(){{$}}
// CELLS-LABEL: {{^}}cells fg_OtherAwaiter{{$}}
// CELLS-NEXT: {{^}}  Local(_Key) EXACT{{$}}
// CELLS-NEXT: {{^}}  Local(_Key') EXACT{{$}}
// CELLS-NEXT: {{^}}  Temporary#1(MaterializeTemporaryExpr) OPEN by 8 call result object (C2): call @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-NEXT: {{^}}  Local(pEntry) EXACT{{$}}
// CELLS-NEXT: {{^}}  Temporary#4(MaterializeTemporaryExpr) EXACT{{$}}
// CELLS-NEXT: {{^}}  Temporary#5(MaterializeTemporaryExpr) OPEN by 8 call result object (C2): call @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-NEXT: {{^}}  Temporary#8(MaterializeTemporaryExpr) OPEN by 8 call result object (C2): call @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-NEXT: {{^}}  Temporary#9(MaterializeTemporaryExpr) OPEN by 8 call result object (C2): call @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-NEXT: {{^}}  Temporary#12(MaterializeTemporaryExpr) OPEN by 8 call result object (C2): call @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-LABEL: {{^}}cells fg_OtherAwaiter(int)::(lambda)::operator(){{$}}
// CELLS-LABEL: {{^}}cells fg_GuardUsed{{$}}
// CELLS-NEXT: {{^}}  Local(_Key) EXACT{{$}}
// CELLS-NEXT: {{^}}  Local(_Key') OPEN by 3 store bind: store @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-NEXT: {{^}}  Temporary#1(MaterializeTemporaryExpr) OPEN by 8 call result object (C2): call @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-NEXT: {{^}}  Local(pEntry) OPEN by 3 store bind: store @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-NEXT: {{^}}  Temporary#4(MaterializeTemporaryExpr) OPEN by 8 call argument: call @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-NEXT: {{^}}  Temporary#5(MaterializeTemporaryExpr) OPEN by 8 call result object (C2): call @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-NEXT: {{^}}  Temporary#8(MaterializeTemporaryExpr) OPEN by 8 call result object (C2): call @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-NEXT: {{^}}  Temporary#9(MaterializeTemporaryExpr) OPEN by 8 call result object (C2): call @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-NEXT: {{^}}  Temporary#12(MaterializeTemporaryExpr) OPEN by 8 call result object (C2): call @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-LABEL: {{^}}cells fg_GuardUsed(int)::(lambda)::operator(){{$}}
// CELLS-LABEL: {{^}}cells fg_InInitializers{{$}}
// CELLS-NEXT: {{^}}  Temporary#1(MaterializeTemporaryExpr) OPEN by 8 call result object (C2): call @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-NEXT: {{^}}  Local(p) EXACT{{$}}
// CELLS-NEXT: {{^}}  Temporary#4(MaterializeTemporaryExpr) EXACT{{$}}
// CELLS-NEXT: {{^}}  Temporary#5(MaterializeTemporaryExpr) OPEN by 8 call result object (C2): call @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-NEXT: {{^}}  Temporary#8(MaterializeTemporaryExpr) OPEN by 8 call result object (C2): call @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-NEXT: {{^}}  Temporary#9(MaterializeTemporaryExpr) OPEN by 8 call result object (C2): call @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-NEXT: {{^}}  Local(k) EXACT{{$}}
// CELLS-NEXT: {{^}}  Temporary#12(MaterializeTemporaryExpr) OPEN by 8 call result object (C2): call @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-NEXT: {{^}}  Temporary#13(MaterializeTemporaryExpr) OPEN by 8 call result object (C2): call @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-NEXT: {{^}}  Local(i) EXACT{{$}}
// CELLS-NEXT: {{^}}  Temporary#16(MaterializeTemporaryExpr) OPEN by 8 call result object (C2): call @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-NEXT: {{^}}  Temporary#17(MaterializeTemporaryExpr) OPEN by 8 call result object (C2): call @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-NEXT: {{^}}  Local(j) EXACT{{$}}
// CELLS-NEXT: {{^}}  Temporary#20(MaterializeTemporaryExpr) OPEN by 8 call result object (C2): call @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-NEXT: {{^}}  Temporary#21(MaterializeTemporaryExpr) OPEN by 8 call result object (C2): call @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-NEXT: {{^}}  Local(r) EXACT{{$}}
// CELLS-NEXT: {{^}}  Temporary#24(MaterializeTemporaryExpr) OPEN by 8 call result object (C2): call @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-NEXT: {{^}}  Temporary#25(MaterializeTemporaryExpr) OPEN by 8 call result object (C2): call @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-NEXT: {{^}}  Local(s) EXACT{{$}}
// CELLS-NEXT: {{^}}  Temporary#28(MaterializeTemporaryExpr) OPEN by 8 call result object (C2): call @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-NEXT: {{^}}  Temporary#29(MaterializeTemporaryExpr) OPEN by 8 call result object (C2): call @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-NEXT: {{^}}  Temporary#32(MaterializeTemporaryExpr) OPEN by 8 call result object (C2): call @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-LABEL: {{^}}cells fg_InInitializers()::(lambda)::operator(){{$}}
// CELLS-LABEL: {{^}}cells fg_AliveOnSomeWays{{$}}
// CELLS-NEXT: {{^}}  Local(_Selector) EXACT{{$}}
// CELLS-NEXT: {{^}}  Local(_Selector') EXACT{{$}}
// CELLS-NEXT: {{^}}  Temporary#1(MaterializeTemporaryExpr) OPEN by 8 call result object (C2): call @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-NEXT: {{^}}  Local(p) EXACT{{$}}
// CELLS-NEXT: {{^}}  Temporary#4(MaterializeTemporaryExpr) EXACT{{$}}
// CELLS-NEXT: {{^}}  Temporary#5(MaterializeTemporaryExpr) OPEN by 8 call result object (C2): call @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-NEXT: {{^}}  Temporary#8(MaterializeTemporaryExpr) OPEN by 8 call result object (C2): call @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-NEXT: {{^}}  Temporary#9(MaterializeTemporaryExpr) OPEN by 8 call result object (C2): call @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-NEXT: {{^}}  Temporary#12(MaterializeTemporaryExpr) OPEN by 8 call result object (C2): call @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-NEXT: {{^}}  Temporary#13(MaterializeTemporaryExpr) OPEN by 8 call result object (C2): call @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-NEXT: {{^}}  Temporary#16(MaterializeTemporaryExpr) OPEN by 8 call result object (C2): call @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-LABEL: {{^}}cells fg_AliveOnSomeWays(int)::(lambda)::operator(){{$}}
// CELLS-LABEL: {{^}}cells fg_TwoRegistrations{{$}}
// CELLS-NEXT: {{^}}  Temporary#1(MaterializeTemporaryExpr) OPEN by 8 call result object (C2): call @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-NEXT: {{^}}  Local(p) EXACT{{$}}
// CELLS-NEXT: {{^}}  Temporary#4(MaterializeTemporaryExpr) EXACT{{$}}
// CELLS-NEXT: {{^}}  Temporary#5(MaterializeTemporaryExpr) OPEN by 8 call result object (C2): call @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-NEXT: {{^}}  Temporary#8(MaterializeTemporaryExpr) EXACT{{$}}
// CELLS-NEXT: {{^}}  Temporary#9(MaterializeTemporaryExpr) OPEN by 8 call result object (C2): call @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-NEXT: {{^}}  Temporary#12(MaterializeTemporaryExpr) OPEN by 8 call result object (C2): call @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-LABEL: {{^}}cells fg_TwoRegistrations()::(lambda)::operator(){{$}}
// CELLS-LABEL: {{^}}cells fg_TwoRegistrations()::(lambda)::operator(){{$}}
// CELLS-LABEL: {{^}}cells fg_CoreturnInHandler{{$}}
// CELLS-NEXT: {{^}}  Temporary#1(MaterializeTemporaryExpr) OPEN by 8 call result object (C2): call @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-NEXT: {{^}}  Local(x) OPEN by 8 call argument: call @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-NEXT: {{^}}  Local(y) EXACT{{$}}
// CELLS-NEXT: {{^}}  Temporary#4(MaterializeTemporaryExpr) EXACT{{$}}
// CELLS-NEXT: {{^}}  Temporary#5(MaterializeTemporaryExpr) OPEN by 8 call result object (C2): call @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-LABEL: {{^}}cells fg_CoreturnLeavesBody{{$}}
// CELLS-NEXT: {{^}}  Temporary#1(MaterializeTemporaryExpr) OPEN by 8 call result object (C2): call @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-NEXT: {{^}}  Local(x) EXACT{{$}}
// CELLS-NEXT: {{^}}  Temporary#4(MaterializeTemporaryExpr) OPEN by 8 call result object (C2): call @{{[0-9]+:[0-9]+}}{{$}}
