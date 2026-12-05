// RUN: clang-tidy %s --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: dump}}" -- -std=c++23 2>/dev/null | FileCheck %s

// A resume registration's callback, spliced into the coroutine (spliceCallback), with a computed goto: walked as the
// coroutine's code now (mal250-review-spliced-refusals.cpp).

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
#define DMibStaticStorage [[clang::annotate("malterlib-static-storage")]]
inline CEntry g_Entry;
DMibStaticStorage CEntry const *g_p;
// A resume registration whose callback, spliced into the coroutine, has a computed goto.
TCFuture<int> fg_Registered(int _Key) {
  g_p = &g_Entry;
  auto OnResume = co_await fg_OnResume([&]() -> CExceptionPointer {
    void *pLabel = &&Label;
    goto *pLabel;
  Label:
    return {};
  });
  co_await fg_Work();
  co_return _Key;
}

// CHECK: root fg_Registered refused: the address of a label
