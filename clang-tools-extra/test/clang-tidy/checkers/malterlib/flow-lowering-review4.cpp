// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: dump}}" %s -- -std=c++2c -Wno-vla-cxx-extension -I %S/Inputs 2>/dev/null | FileCheck %s --enable-var-scope
// The fourth review of the lowering (D1 to D11), each case named by it with
// the spelling it is paired with. The verifier's run (flow-lowering-verify.cpp)
// checks these too.
//
// EXCEPTION OBJECTS (LOWERING.md §5.6): an exception object is made by its
// `throw` and has no lifetime in the IR: no `ends` and no `unwound` lists it,
// on no way. A catch parameter by value is a local of its handler, made from
// it; one by reference names it.
namespace std {
template <class P = void> struct coroutine_handle {
  static coroutine_handle from_address(void *) noexcept;
  template <class O> coroutine_handle(coroutine_handle<O>) noexcept;
  coroutine_handle() noexcept;
  void *address() const noexcept;
};
template <class R, class... A> struct coroutine_traits {
  using promise_type = typename R::promise_type;
};
struct suspend_always {
  bool await_ready() const noexcept { return false; }
// CHECK-LABEL: root std::suspend_always::await_ready function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: ret [num]  ;{{.*}}
// CHECK-NEXT: goto -> B2
  void await_suspend(coroutine_handle<>) const noexcept {}
// CHECK-LABEL: root std::suspend_always::await_suspend function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(#param0)  ;{{.*}}
// CHECK-NEXT: decl Local(#param0)  ;{{.*}}
// CHECK-NEXT: goto -> B1
  void await_resume() const noexcept {}
// CHECK-LABEL: root std::suspend_always::await_resume function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
};
struct strong_ordering {
  int v;
  constexpr strong_ordering(int x) : v(x) {}
// CHECK-LABEL: root std::strong_ordering::strong_ordering function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(x) x  ;{{.*}}
// CHECK-NEXT: decl Local(x)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(x)  ;{{.*}}
// CHECK-NEXT: store init This.Field(v) [%1]  ;{{.*}}
// CHECK-NEXT: initdone This.Field(v)  ;{{.*}}
// CHECK-NEXT: goto -> B2
  static const strong_ordering less, equal, greater;
};
inline constexpr strong_ordering strong_ordering::less{-1},
// CHECK-LABEL: root std::strong_ordering::less initializer
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = compute [num]  ;{{.*}}
// CHECK-NEXT: construct Global(less) std::strong_ordering::strong_ordering [%1] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B3
    strong_ordering::equal{0}, strong_ordering::greater{1};
// CHECK-LABEL: root std::strong_ordering::equal initializer
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: construct Global(equal) std::strong_ordering::strong_ordering [num] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B3
// CHECK-LABEL: root std::strong_ordering::greater initializer
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: construct Global(greater) std::strong_ordering::strong_ordering [num] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B3
struct weak_ordering {
  int v;
  constexpr weak_ordering(int x) : v(x) {}
// CHECK-LABEL: root std::weak_ordering::weak_ordering function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(x) x  ;{{.*}}
// CHECK-NEXT: decl Local(x)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(x)  ;{{.*}}
// CHECK-NEXT: store init This.Field(v) [%1]  ;{{.*}}
// CHECK-NEXT: initdone This.Field(v)  ;{{.*}}
// CHECK-NEXT: goto -> B2
  weak_ordering(strong_ordering s) : v(s.v) {}
// CHECK-LABEL: root std::weak_ordering::weak_ordering function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(s) s  ;{{.*}}
// CHECK-NEXT: decl Local(s)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(s).Field(v)  ;{{.*}}
// CHECK-NEXT: store init This.Field(v) [%1]  ;{{.*}}
// CHECK-NEXT: initdone This.Field(v)  ;{{.*}}
// CHECK-NEXT: goto -> B2
};
class type_info;
} // namespace std
struct D {
  D();
  D(int);
  D(const D &);
  D(D &&);
  ~D();
  int v;
};
struct E {
  E();
  E(const E &);
  ~E();
  int v;
};
int g();
void use(int);
void usep(const void *);
struct Aw {
  D held;
  bool await_ready();
  std::coroutine_handle<> await_suspend(std::coroutine_handle<>);
  int await_resume();
  ~Aw();
};
struct Plain {
  bool await_ready();
  void await_suspend(std::coroutine_handle<>);
  int await_resume();
};
struct Task {
  struct promise_type {
    promise_type();
    ~promise_type();
    Task get_return_object();
    std::suspend_always initial_suspend() noexcept;
    std::suspend_always final_suspend() noexcept;
    void unhandled_exception();
    void return_value(int);
    Plain yield_value(int *);
  };
  ~Task();
};
struct Awaitable {
  Aw operator co_await();
};
Aw mkAw();

// D1: a branch before a declaration in a handler / none: nothing of the
// exception ends, in the handler or at its end.
namespace D1 {
void f1() { try { throw E(); } catch (E &e) { if (g()) return; D d; use(e.v); } }
// CHECK-LABEL: root D1::f1 function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: construct Exception#1(CXXThrowExpr) E::E throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B3
// CHECK:  B2
// CHECK-NEXT: decl Exception#1(CXXThrowExpr)  ;{{.*}}
// CHECK-NEXT: throw Exception#1(CXXThrowExpr) throws  ;{{.*}}
// CHECK-NEXT: goto -> !B3
// CHECK:  B3
// CHECK-NEXT: dispatch -> B4 !B14
// CHECK:  B4
// CHECK-NEXT: catchparam Local(e)  ;{{.*}}
// CHECK-NEXT: decl Local(e)  ;{{.*}}
// CHECK-NEXT: %1 = call direct g throws  ;{{.*}}
// CHECK-NEXT: goto -> B5 !B12
// CHECK:  B5
// CHECK-NEXT: %2 = compute [%1]  ;{{.*}}
// CHECK-NEXT: branch %2 -> B6 B7
// CHECK:  B6
// CHECK-NEXT: ret  ;{{.*}}
// CHECK-NEXT: ends [Local(e)]  ;{{.*}}
// CHECK-NEXT: goto -> B13
// CHECK:  B7
// CHECK-NEXT: construct Local(d) D::D throws  ;{{.*}}
// CHECK-NEXT: goto -> B8 !B11
// CHECK:  B8
// CHECK-NEXT: decl Local(d)  ;{{.*}}
// CHECK-NEXT: %3 = load Local(e)  ;{{.*}}
// CHECK-NEXT: %4 = deref %3  ;{{.*}}
// CHECK-NEXT: %5 = field %4 v  ;{{.*}}
// CHECK-NEXT: %6 = load %5  ;{{.*}}
// CHECK-NEXT: call direct use [%6] throws  ;{{.*}}
// CHECK-NEXT: goto -> B9 !B10
// CHECK:  B9
// CHECK-NEXT: ends [Local(d) D::~D, Local(e)]  ;{{.*}}
// CHECK-NEXT: goto -> B13
// CHECK:  B10
// CHECK-NEXT: unwound [Local(d), Local(e)]  ;{{.*}}
// CHECK-NEXT: goto -> B14
// CHECK:  B11
// CHECK-NEXT: unwound [Local(e)]  ;{{.*}}
// CHECK-NEXT: goto -> B14
// CHECK:  B12
// CHECK-NEXT: unwound [Local(e)]  ;{{.*}}
// CHECK-NEXT: goto -> B14
void f2() { try { throw E(); } catch (E &e) { D d; use(e.v); } }
// CHECK-LABEL: root D1::f2 function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: construct Exception#1(CXXThrowExpr) E::E throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B3
// CHECK:  B2
// CHECK-NEXT: decl Exception#1(CXXThrowExpr)  ;{{.*}}
// CHECK-NEXT: throw Exception#1(CXXThrowExpr) throws  ;{{.*}}
// CHECK-NEXT: goto -> !B3
// CHECK:  B3
// CHECK-NEXT: dispatch -> B4 !B10
// CHECK:  B4
// CHECK-NEXT: catchparam Local(e)  ;{{.*}}
// CHECK-NEXT: decl Local(e)  ;{{.*}}
// CHECK-NEXT: construct Local(d) D::D throws  ;{{.*}}
// CHECK-NEXT: goto -> B5 !B8
// CHECK:  B5
// CHECK-NEXT: decl Local(d)  ;{{.*}}
// CHECK-NEXT: %1 = load Local(e)  ;{{.*}}
// CHECK-NEXT: %2 = deref %1  ;{{.*}}
// CHECK-NEXT: %3 = field %2 v  ;{{.*}}
// CHECK-NEXT: %4 = load %3  ;{{.*}}
// CHECK-NEXT: call direct use [%4] throws  ;{{.*}}
// CHECK-NEXT: goto -> B6 !B7
// CHECK:  B6
// CHECK-NEXT: ends [Local(d) D::~D, Local(e)]  ;{{.*}}
// CHECK-NEXT: goto -> B9
// CHECK:  B7
// CHECK-NEXT: unwound [Local(d), Local(e)]  ;{{.*}}
// CHECK-NEXT: goto -> B10
// CHECK:  B8
// CHECK-NEXT: unwound [Local(e)]  ;{{.*}}
// CHECK-NEXT: goto -> B10
// The same cause placed a function-try-block's rethrow: a constructor's
// handler with a branch before a declaration / none rethrows at its end.
struct C3 { D m; C3(); C3(int); };
C3::C3() try : m() { use(0); } catch (...) { if (g()) use(1); D d; use(2); }
// CHECK-LABEL: root D1::C3::C3 function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: construct This.Field(m) D::D throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B3
// CHECK:  B2
// CHECK-NEXT: initdone This.Field(m)  ;{{.*}}
// CHECK-NEXT: call direct use [num] throws  ;{{.*}}
// CHECK-NEXT: goto -> B12 !B3
// CHECK:  B3
// CHECK-NEXT: dispatch -> B4
// CHECK:  B4
// CHECK-NEXT: %1 = call direct g throws  ;{{.*}}
// CHECK-NEXT: goto -> B5 !B13
// CHECK:  B5
// CHECK-NEXT: %2 = compute [%1]  ;{{.*}}
// CHECK-NEXT: branch %2 -> B6 B7
// CHECK:  B6
// CHECK-NEXT: call direct use [num] throws  ;{{.*}}
// CHECK-NEXT: goto -> B7 !B13
// CHECK:  B7
// CHECK-NEXT: construct Local(d) D::D throws  ;{{.*}}
// CHECK-NEXT: goto -> B8 !B13
// CHECK:  B8
// CHECK-NEXT: decl Local(d)  ;{{.*}}
// CHECK-NEXT: call direct use [num] throws  ;{{.*}}
// CHECK-NEXT: goto -> B9 !B11
// CHECK:  B9
// CHECK-NEXT: ends [Local(d) D::~D]  ;{{.*}}
// CHECK-NEXT: goto -> B10
// CHECK:  B10
// CHECK-NEXT: throw throws  ;{{.*}}
// CHECK-NEXT: goto -> !B13
// CHECK:  B11
// CHECK-NEXT: unwound [Local(d)]  ;{{.*}}
// CHECK-NEXT: goto -> B13
C3::C3(int) try : m() { use(0); } catch (...) { D d; use(2); }
// CHECK-LABEL: root D1::C3::C3 function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(#param0)  ;{{.*}}
// CHECK-NEXT: decl Local(#param0)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: construct This.Field(m) D::D throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B3
// CHECK:  B2
// CHECK-NEXT: initdone This.Field(m)  ;{{.*}}
// CHECK-NEXT: call direct use [num] throws  ;{{.*}}
// CHECK-NEXT: goto -> B9 !B3
// CHECK:  B3
// CHECK-NEXT: dispatch -> B4
// CHECK:  B4
// CHECK-NEXT: construct Local(d) D::D throws  ;{{.*}}
// CHECK-NEXT: goto -> B5 !B10
// CHECK:  B5
// CHECK-NEXT: decl Local(d)  ;{{.*}}
// CHECK-NEXT: call direct use [num] throws  ;{{.*}}
// CHECK-NEXT: goto -> B6 !B8
// CHECK:  B6
// CHECK-NEXT: ends [Local(d) D::~D]  ;{{.*}}
// CHECK-NEXT: goto -> B7
// CHECK:  B7
// CHECK-NEXT: throw throws  ;{{.*}}
// CHECK-NEXT: goto -> !B10
// CHECK:  B8
// CHECK-NEXT: unwound [Local(d)]  ;{{.*}}
// CHECK-NEXT: goto -> B10
} // namespace D1

// D2: leaving two handlers at once / one.
namespace D2 {
void f1() { try { throw E(); } catch (E &e) { try { throw D(); } catch (D &d) { return; } } }
// CHECK-LABEL: root D2::f1 function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: construct Exception#1(CXXThrowExpr) E::E throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B3
// CHECK:  B2
// CHECK-NEXT: decl Exception#1(CXXThrowExpr)  ;{{.*}}
// CHECK-NEXT: throw Exception#1(CXXThrowExpr) throws  ;{{.*}}
// CHECK-NEXT: goto -> !B3
// CHECK:  B3
// CHECK-NEXT: dispatch -> B4 !B10
// CHECK:  B4
// CHECK-NEXT: catchparam Local(e)  ;{{.*}}
// CHECK-NEXT: decl Local(e)  ;{{.*}}
// CHECK-NEXT: construct Exception#2(CXXThrowExpr) D::D throws  ;{{.*}}
// CHECK-NEXT: goto -> B5 !B6
// CHECK:  B5
// CHECK-NEXT: decl Exception#2(CXXThrowExpr)  ;{{.*}}
// CHECK-NEXT: throw Exception#2(CXXThrowExpr) throws  ;{{.*}}
// CHECK-NEXT: goto -> !B6
// CHECK:  B6
// CHECK-NEXT: dispatch -> B7 !B8
// CHECK:  B7
// CHECK-NEXT: catchparam Local(d)  ;{{.*}}
// CHECK-NEXT: decl Local(d)  ;{{.*}}
// CHECK-NEXT: ret  ;{{.*}}
// CHECK-NEXT: ends [Local(d), Local(e)]  ;{{.*}}
// CHECK-NEXT: goto -> B9
// CHECK:  B8
// CHECK-NEXT: unwound [Local(e)]  ;{{.*}}
// CHECK-NEXT: goto -> B10
void f2() { try { throw E(); } catch (E &e) { return; } }
// CHECK-LABEL: root D2::f2 function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: construct Exception#1(CXXThrowExpr) E::E throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B3
// CHECK:  B2
// CHECK-NEXT: decl Exception#1(CXXThrowExpr)  ;{{.*}}
// CHECK-NEXT: throw Exception#1(CXXThrowExpr) throws  ;{{.*}}
// CHECK-NEXT: goto -> !B3
// CHECK:  B3
// CHECK-NEXT: dispatch -> B4 !B6
// CHECK:  B4
// CHECK-NEXT: catchparam Local(e)  ;{{.*}}
// CHECK-NEXT: decl Local(e)  ;{{.*}}
// CHECK-NEXT: ret  ;{{.*}}
// CHECK-NEXT: ends [Local(e)]  ;{{.*}}
// CHECK-NEXT: goto -> B5
} // namespace D2

// A catch parameter by value (a local of the handler) / by reference.
namespace Catch {
void f1() { try { throw E(); } catch (E e) { use(e.v); } }
// CHECK-LABEL: root Catch::f1 function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: construct Exception#1(CXXThrowExpr) E::E throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B3
// CHECK:  B2
// CHECK-NEXT: decl Exception#1(CXXThrowExpr)  ;{{.*}}
// CHECK-NEXT: throw Exception#1(CXXThrowExpr) throws  ;{{.*}}
// CHECK-NEXT: goto -> !B3
// CHECK:  B3
// CHECK-NEXT: dispatch -> B4 !B8
// CHECK:  B4
// CHECK-NEXT: catchparam Local(e)  ;{{.*}}
// CHECK-NEXT: construct Local(e) E::E [unknown]  ;{{.*}}
// CHECK-NEXT: decl Local(e)  ;{{.*}}
// CHECK-NEXT: %1 = load Local(e).Field(v)  ;{{.*}}
// CHECK-NEXT: call direct use [%1] throws  ;{{.*}}
// CHECK-NEXT: goto -> B5 !B6
// CHECK:  B5
// CHECK-NEXT: ends [Local(e) E::~E]  ;{{.*}}
// CHECK-NEXT: goto -> B7
// CHECK:  B6
// CHECK-NEXT: unwound [Local(e)]  ;{{.*}}
// CHECK-NEXT: goto -> B8
void f2() { try { throw E(); } catch (const E &e) { use(e.v); } }
// CHECK-LABEL: root Catch::f2 function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: construct Exception#1(CXXThrowExpr) E::E throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B3
// CHECK:  B2
// CHECK-NEXT: decl Exception#1(CXXThrowExpr)  ;{{.*}}
// CHECK-NEXT: throw Exception#1(CXXThrowExpr) throws  ;{{.*}}
// CHECK-NEXT: goto -> !B3
// CHECK:  B3
// CHECK-NEXT: dispatch -> B4 !B8
// CHECK:  B4
// CHECK-NEXT: catchparam Local(e)  ;{{.*}}
// CHECK-NEXT: decl Local(e)  ;{{.*}}
// CHECK-NEXT: %1 = load Local(e)  ;{{.*}}
// CHECK-NEXT: %2 = deref %1  ;{{.*}}
// CHECK-NEXT: %3 = field %2 v  ;{{.*}}
// CHECK-NEXT: %4 = load %3  ;{{.*}}
// CHECK-NEXT: call direct use [%4] throws  ;{{.*}}
// CHECK-NEXT: goto -> B5 !B6
// CHECK:  B5
// CHECK-NEXT: ends [Local(e)]  ;{{.*}}
// CHECK-NEXT: goto -> B7
// CHECK:  B6
// CHECK-NEXT: unwound [Local(e)]  ;{{.*}}
// CHECK-NEXT: goto -> B8
} // namespace Catch

// D4: `co_return` in a handler then `unhandled_exception` / no handler; and
// the coroutine's unwind exit, an exception's way: `unwound` of the
// parameter.
namespace D4 {
Task c1() { try { throw E(); } catch (E &e) { co_return e.v; } co_return 0; }
// CHECK-LABEL: root D4::c1 function
// CHECK-NEXT: context 1 coroutine-part in 0
// CHECK-NEXT: context 2 coroutine-part in 0
// CHECK-NEXT: context 3 coroutine-part in 0
// CHECK-NEXT: context 4 coroutine-part in 0
// CHECK-NEXT: context 5 root in 0
// CHECK-NEXT: context 6 coroutine-part in 0
// CHECK-NEXT: context 7 coroutine-part in 0
// CHECK-NEXT: context 8 coroutine-part in 0
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = call language __builtin_coro_size  ;{{.*}} ctx 1
// CHECK-NEXT: %2 = call language operator new [%1] throws  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B2 !B25
// CHECK:  B2
// CHECK-NEXT: construct Local(__promise) Task::promise_type::promise_type throws  ;{{.*}} ctx 2
// CHECK-NEXT: goto -> B3 !B25
// CHECK:  B3
// CHECK-NEXT: decl frame Local(__promise)  ;{{.*}} ctx 2
// CHECK-NEXT: goto -> B4
// CHECK:  B4
// CHECK-NEXT: call language Task::promise_type::get_return_object [Local(__promise)] -> ReturnSlot throws  ;{{.*}} ctx 3
// CHECK-NEXT: goto -> B5 !B23
// CHECK:  B5
// CHECK-NEXT: rampret [obj ReturnSlot]  ;{{.*}} ctx 3
// CHECK-NEXT: goto -> B6
// CHECK:  B6
// CHECK-NEXT: call language Task::promise_type::initial_suspend [Local(__promise)] -> Temporary#1(MaterializeTemporaryExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: decl Temporary#1(MaterializeTemporaryExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: %3 = call language std::suspend_always::await_ready [Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}} ctx 4
// CHECK-NEXT: branch %3 -> B8 B7
// CHECK:  B7
// CHECK-NEXT: %4 = call language __builtin_coro_frame  ;{{.*}} ctx 4
// CHECK-NEXT: call language std::coroutine_handle<Task::promise_type>::from_address [%4] -> Temporary#2(CallExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: decl Temporary#2(CallExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: construct Temporary#3(ImplicitCastExpr) std::coroutine_handle<>::coroutine_handle [obj Temporary#2(CallExpr)]  ;{{.*}} ctx 4
// CHECK-NEXT: decl Temporary#3(ImplicitCastExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: call language std::suspend_always::await_suspend [Temporary#1(MaterializeTemporaryExpr), obj Temporary#3(ImplicitCastExpr)]  ;{{.*}} ctx 4
// CHECK-NEXT: suspend initial  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B8 ~B20
// CHECK:  B8
// CHECK-NEXT: call language std::suspend_always::await_resume [Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}} ctx 4
// CHECK-NEXT: ends [Temporary#1(MaterializeTemporaryExpr), maybe Temporary#2(CallExpr), maybe Temporary#3(ImplicitCastExpr)]  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B9
// CHECK:  B9
// CHECK-NEXT: construct Exception#4(CXXThrowExpr) E::E throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B10 !B11
// CHECK:  B10
// CHECK-NEXT: decl Exception#4(CXXThrowExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: throw Exception#4(CXXThrowExpr) throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> !B11
// CHECK:  B11
// CHECK-NEXT: dispatch -> B12 !B15
// CHECK:  B12
// CHECK-NEXT: catchparam Local(e)  ;{{.*}} ctx 5
// CHECK-NEXT: decl Local(e)  ;{{.*}} ctx 5
// CHECK-NEXT: %5 = load Local(e)  ;{{.*}} ctx 5
// CHECK-NEXT: %6 = deref %5  ;{{.*}} ctx 5
// CHECK-NEXT: %7 = field %6 v  ;{{.*}} ctx 5
// CHECK-NEXT: %8 = load %7  ;{{.*}} ctx 5
// CHECK-NEXT: call language Task::promise_type::return_value [Local(__promise), %8] throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B13 !B14
// CHECK:  B13
// CHECK-NEXT: coret  ;{{.*}} ctx 5
// CHECK-NEXT: ends [Local(e)]  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B16
// CHECK:  B14
// CHECK-NEXT: unwound [Local(e)]  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B15
// CHECK:  B15
// CHECK-NEXT: call language Task::promise_type::unhandled_exception [Local(__promise)] throws  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B16 !B25
// CHECK:  B16
// CHECK-NEXT: call language Task::promise_type::final_suspend [Local(__promise)] -> Temporary#5(MaterializeTemporaryExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: decl Temporary#5(MaterializeTemporaryExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: %9 = call language std::suspend_always::await_ready [Temporary#5(MaterializeTemporaryExpr)]  ;{{.*}} ctx 7
// CHECK-NEXT: branch %9 -> B18 B17
// CHECK:  B17
// CHECK-NEXT: %10 = call language __builtin_coro_frame  ;{{.*}} ctx 7
// CHECK-NEXT: call language std::coroutine_handle<Task::promise_type>::from_address [%10] -> Temporary#6(CallExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: decl Temporary#6(CallExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: construct Temporary#7(ImplicitCastExpr) std::coroutine_handle<>::coroutine_handle [obj Temporary#6(CallExpr)]  ;{{.*}} ctx 7
// CHECK-NEXT: decl Temporary#7(ImplicitCastExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: call language std::suspend_always::await_suspend [Temporary#5(MaterializeTemporaryExpr), obj Temporary#7(ImplicitCastExpr)]  ;{{.*}} ctx 7
// CHECK-NEXT: suspend final  ;{{.*}} ctx 7
// CHECK-NEXT: goto -> B18 ~B19
// CHECK:  B18
// CHECK-NEXT: call language std::suspend_always::await_resume [Temporary#5(MaterializeTemporaryExpr)]  ;{{.*}} ctx 7
// CHECK-NEXT: ends [Temporary#5(MaterializeTemporaryExpr), maybe Temporary#6(CallExpr), maybe Temporary#7(ImplicitCastExpr)]  ;{{.*}} ctx 7
// CHECK-NEXT: goto -> B21
// CHECK:  B19
// CHECK-NEXT: ends destroying [Temporary#5(MaterializeTemporaryExpr), Temporary#6(CallExpr), Temporary#7(ImplicitCastExpr)]  ;{{.*}} ctx 7
// CHECK-NEXT: goto -> B21
// CHECK:  B20
// CHECK-NEXT: ends destroying [Temporary#1(MaterializeTemporaryExpr), Temporary#2(CallExpr), Temporary#3(ImplicitCastExpr)]  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B21
// CHECK:  B21
// CHECK-NEXT: ends [Local(__promise) Task::promise_type::~promise_type]  ;{{.*}}
// CHECK-NEXT: goto -> B22
// CHECK:  B22
// CHECK-NEXT: %11 = call language __builtin_coro_frame  ;{{.*}} ctx 8
// CHECK-NEXT: %12 = call language __builtin_coro_free [%11]  ;{{.*}} ctx 8
// CHECK-NEXT: %13 = call language __builtin_coro_size  ;{{.*}} ctx 8
// CHECK-NEXT: call language operator delete [%12, %13]  ;{{.*}} ctx 8
// CHECK-NEXT: goto -> B24
// CHECK:  B23
// CHECK-NEXT: unwound [Local(__promise)]  ;{{.*}} ctx 3
// CHECK-NEXT: goto -> B25
Task c2(D a) { D x; co_await Awaitable(); co_return x.v; }
// CHECK-LABEL: root D4::c2 function
// CHECK-NEXT: context 1 coroutine-part in 0
// CHECK-NEXT: context 2 coroutine-part in 0
// CHECK-NEXT: context 3 coroutine-part in 0
// CHECK-NEXT: context 4 coroutine-part in 0
// CHECK-NEXT: context 5 coroutine-part in 0
// CHECK-NEXT: context 6 root in 0
// CHECK-NEXT: context 7 coroutine-part in 0
// CHECK-NEXT: context 8 coroutine-part in 0
// CHECK-NEXT: context 9 coroutine-part in 0
// CHECK:  B0 entry
// CHECK-NEXT: param Local(a) a  ;{{.*}}
// CHECK-NEXT: decl Local(a)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = call language __builtin_coro_size  ;{{.*}} ctx 1
// CHECK-NEXT: %2 = call language operator new [%1] throws  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B2 !B38
// CHECK:  B2
// CHECK-NEXT: construct Local(a') D::D [&Local(a)] throws  ;{{.*}} ctx 2
// CHECK-NEXT: goto -> B3 !B38
// CHECK:  B3
// CHECK-NEXT: decl frame Local(a')  ;{{.*}} ctx 2
// CHECK-NEXT: goto -> B4
// CHECK:  B4
// CHECK-NEXT: construct Local(__promise) Task::promise_type::promise_type throws  ;{{.*}} ctx 3
// CHECK-NEXT: goto -> B5 !B36
// CHECK:  B5
// CHECK-NEXT: decl frame Local(__promise)  ;{{.*}} ctx 3
// CHECK-NEXT: goto -> B6
// CHECK:  B6
// CHECK-NEXT: call language Task::promise_type::get_return_object [Local(__promise)] -> ReturnSlot throws  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B7 !B35
// CHECK:  B7
// CHECK-NEXT: rampret [obj ReturnSlot]  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B8
// CHECK:  B8
// CHECK-NEXT: ends [Local(a) D::~D]  ;{{.*}}
// CHECK-NEXT: goto -> B9
// CHECK:  B9
// CHECK-NEXT: call language Task::promise_type::initial_suspend [Local(__promise)] -> Temporary#1(MaterializeTemporaryExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: decl Temporary#1(MaterializeTemporaryExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: %3 = call language std::suspend_always::await_ready [Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: branch %3 -> B11 B10
// CHECK:  B10
// CHECK-NEXT: %4 = call language __builtin_coro_frame  ;{{.*}} ctx 5
// CHECK-NEXT: call language std::coroutine_handle<Task::promise_type>::from_address [%4] -> Temporary#2(CallExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: decl Temporary#2(CallExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: construct Temporary#3(ImplicitCastExpr) std::coroutine_handle<>::coroutine_handle [obj Temporary#2(CallExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: decl Temporary#3(ImplicitCastExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: call language std::suspend_always::await_suspend [Temporary#1(MaterializeTemporaryExpr), obj Temporary#3(ImplicitCastExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: suspend initial  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B11 ~B32
// CHECK:  B11
// CHECK-NEXT: call language std::suspend_always::await_resume [Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: ends [Temporary#1(MaterializeTemporaryExpr), maybe Temporary#2(CallExpr), maybe Temporary#3(ImplicitCastExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B12
// CHECK:  B12
// CHECK-NEXT: construct Local(x) D::D throws  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B13 !B27
// CHECK:  B13
// CHECK-NEXT: decl Local(x)  ;{{.*}} ctx 6
// CHECK-NEXT: construct Temporary#4(MaterializeTemporaryExpr) Awaitable::Awaitable  ;{{.*}} ctx 6
// CHECK-NEXT: decl Temporary#4(MaterializeTemporaryExpr)  ;{{.*}} ctx 6
// CHECK-NEXT: call language Awaitable::operator co_await [Temporary#4(MaterializeTemporaryExpr)] -> Temporary#5(MaterializeTemporaryExpr) throws  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B14 !B26
// CHECK:  B14
// CHECK-NEXT: decl Temporary#5(MaterializeTemporaryExpr)  ;{{.*}} ctx 6
// CHECK-NEXT: %5 = call language Aw::await_ready [Temporary#5(MaterializeTemporaryExpr)] throws  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B15 !B25
// CHECK:  B15
// CHECK-NEXT: branch %5 -> B18 B16
// CHECK:  B16
// CHECK-NEXT: %6 = call language __builtin_coro_frame  ;{{.*}} ctx 6
// CHECK-NEXT: call language std::coroutine_handle<Task::promise_type>::from_address [%6] -> Temporary#6(CallExpr)  ;{{.*}} ctx 6
// CHECK-NEXT: decl Temporary#6(CallExpr)  ;{{.*}} ctx 6
// CHECK-NEXT: construct Temporary#7(ImplicitCastExpr) std::coroutine_handle<>::coroutine_handle [obj Temporary#6(CallExpr)]  ;{{.*}} ctx 6
// CHECK-NEXT: decl Temporary#7(ImplicitCastExpr)  ;{{.*}} ctx 6
// CHECK-NEXT: call language Aw::await_suspend [Temporary#5(MaterializeTemporaryExpr), obj Temporary#7(ImplicitCastExpr)] -> Temporary#8(MaterializeTemporaryExpr) throws  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B17 !B24
// CHECK:  B17
// CHECK-NEXT: decl Temporary#8(MaterializeTemporaryExpr)  ;{{.*}} ctx 6
// CHECK-NEXT: %7 = call language std::coroutine_handle<>::address [Temporary#8(MaterializeTemporaryExpr)]  ;{{.*}} ctx 6
// CHECK-NEXT: suspend await  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B18 ~B23
// CHECK:  B18
// CHECK-NEXT: %8 = call language Aw::await_resume [Temporary#5(MaterializeTemporaryExpr)] throws  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B19 !B22
// CHECK:  B19
// CHECK-NEXT: ends [Temporary#4(MaterializeTemporaryExpr), Temporary#5(MaterializeTemporaryExpr) Aw::~Aw, maybe Temporary#6(CallExpr), maybe Temporary#7(ImplicitCastExpr), maybe Temporary#8(MaterializeTemporaryExpr)]  ;{{.*}} ctx 6
// CHECK-NEXT: %9 = load Local(x).Field(v)  ;{{.*}} ctx 6
// CHECK-NEXT: call language Task::promise_type::return_value [Local(__promise), %9] throws  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B20 !B21
// CHECK:  B20
// CHECK-NEXT: coret  ;{{.*}} ctx 6
// CHECK-NEXT: ends [Local(x) D::~D]  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B28
// CHECK:  B21
// CHECK-NEXT: unwound [Local(x)]  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B27
// CHECK:  B22
// CHECK-NEXT: unwound [Local(x), Temporary#4(MaterializeTemporaryExpr), Temporary#5(MaterializeTemporaryExpr), Temporary#6(CallExpr), Temporary#7(ImplicitCastExpr), Temporary#8(MaterializeTemporaryExpr)]  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B27
// CHECK:  B23
// CHECK-NEXT: ends destroying [Local(x) D::~D, Temporary#4(MaterializeTemporaryExpr), Temporary#5(MaterializeTemporaryExpr) Aw::~Aw, Temporary#6(CallExpr), Temporary#7(ImplicitCastExpr), Temporary#8(MaterializeTemporaryExpr)]  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B33
// CHECK:  B24
// CHECK-NEXT: unwound [Local(x), Temporary#4(MaterializeTemporaryExpr), Temporary#5(MaterializeTemporaryExpr), Temporary#6(CallExpr), Temporary#7(ImplicitCastExpr)]  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B27
// CHECK:  B25
// CHECK-NEXT: unwound [Local(x), Temporary#4(MaterializeTemporaryExpr), Temporary#5(MaterializeTemporaryExpr)]  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B27
// CHECK:  B26
// CHECK-NEXT: unwound [Local(x), Temporary#4(MaterializeTemporaryExpr)]  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B27
// CHECK:  B27
// CHECK-NEXT: call language Task::promise_type::unhandled_exception [Local(__promise)] throws  ;{{.*}} ctx 7
// CHECK-NEXT: goto -> B28 !B38
// CHECK:  B28
// CHECK-NEXT: call language Task::promise_type::final_suspend [Local(__promise)] -> Temporary#9(MaterializeTemporaryExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: decl Temporary#9(MaterializeTemporaryExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: %10 = call language std::suspend_always::await_ready [Temporary#9(MaterializeTemporaryExpr)]  ;{{.*}} ctx 8
// CHECK-NEXT: branch %10 -> B30 B29
// CHECK:  B29
// CHECK-NEXT: %11 = call language __builtin_coro_frame  ;{{.*}} ctx 8
// CHECK-NEXT: call language std::coroutine_handle<Task::promise_type>::from_address [%11] -> Temporary#10(CallExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: decl Temporary#10(CallExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: construct Temporary#11(ImplicitCastExpr) std::coroutine_handle<>::coroutine_handle [obj Temporary#10(CallExpr)]  ;{{.*}} ctx 8
// CHECK-NEXT: decl Temporary#11(ImplicitCastExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: call language std::suspend_always::await_suspend [Temporary#9(MaterializeTemporaryExpr), obj Temporary#11(ImplicitCastExpr)]  ;{{.*}} ctx 8
// CHECK-NEXT: suspend final  ;{{.*}} ctx 8
// CHECK-NEXT: goto -> B30 ~B31
// CHECK:  B30
// CHECK-NEXT: call language std::suspend_always::await_resume [Temporary#9(MaterializeTemporaryExpr)]  ;{{.*}} ctx 8
// CHECK-NEXT: ends [Temporary#9(MaterializeTemporaryExpr), maybe Temporary#10(CallExpr), maybe Temporary#11(ImplicitCastExpr)]  ;{{.*}} ctx 8
// CHECK-NEXT: goto -> B33
// CHECK:  B31
// CHECK-NEXT: ends destroying [Temporary#10(CallExpr), Temporary#11(ImplicitCastExpr), Temporary#9(MaterializeTemporaryExpr)]  ;{{.*}} ctx 8
// CHECK-NEXT: goto -> B33
// CHECK:  B32
// CHECK-NEXT: ends destroying [Temporary#1(MaterializeTemporaryExpr), Temporary#2(CallExpr), Temporary#3(ImplicitCastExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B33
// CHECK:  B33
// CHECK-NEXT: ends [Local(__promise) Task::promise_type::~promise_type, Local(a') D::~D]  ;{{.*}}
// CHECK-NEXT: goto -> B34
// CHECK:  B34
// CHECK-NEXT: %12 = call language __builtin_coro_frame  ;{{.*}} ctx 9
// CHECK-NEXT: %13 = call language __builtin_coro_free [%12]  ;{{.*}} ctx 9
// CHECK-NEXT: %14 = call language __builtin_coro_size  ;{{.*}} ctx 9
// CHECK-NEXT: call language operator delete [%13, %14]  ;{{.*}} ctx 9
// CHECK-NEXT: goto -> B37
// CHECK:  B35
// CHECK-NEXT: unwound [Local(__promise), Local(a')]  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B38
// CHECK:  B36
// CHECK-NEXT: unwound [Local(a')]  ;{{.*}} ctx 3
// CHECK-NEXT: goto -> B38
} // namespace D4

// D3, the limit (LOWERING.md §5.6): braces or captures under construction /
// a constructor's arguments. Destroyed at the suspension, the constructor's
// argument object `D()` ends on the destroy way; `p.a` and `l.x` don't.
namespace D3 {
struct P { D a; int b; D c; };
// CHECK-LABEL: root D3::P::~P function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: ends [This.Field(a) D::~D, This.Field(c) D::~D]  ;{{.*}}
// CHECK-NEXT: goto -> B2
struct Q { D a; int b; Q(D, int); };
// CHECK-LABEL: root D3::Q::~Q function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: ends [This.Field(a) D::~D]  ;{{.*}}
// CHECK-NEXT: goto -> B2
Task c1() { P p{D(), co_await mkAw(), D()}; co_return p.b; }
// CHECK-LABEL: root D3::c1 function
// CHECK-NEXT: context 1 coroutine-part in 0
// CHECK-NEXT: context 2 coroutine-part in 0
// CHECK-NEXT: context 3 coroutine-part in 0
// CHECK-NEXT: context 4 coroutine-part in 0
// CHECK-NEXT: context 5 root in 0
// CHECK-NEXT: context 6 coroutine-part in 0
// CHECK-NEXT: context 7 coroutine-part in 0
// CHECK-NEXT: context 8 coroutine-part in 0
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = call language __builtin_coro_size  ;{{.*}} ctx 1
// CHECK-NEXT: %2 = call language operator new [%1] throws  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B2 !B35
// CHECK:  B2
// CHECK-NEXT: construct Local(__promise) Task::promise_type::promise_type throws  ;{{.*}} ctx 2
// CHECK-NEXT: goto -> B3 !B35
// CHECK:  B3
// CHECK-NEXT: decl frame Local(__promise)  ;{{.*}} ctx 2
// CHECK-NEXT: goto -> B4
// CHECK:  B4
// CHECK-NEXT: call language Task::promise_type::get_return_object [Local(__promise)] -> ReturnSlot throws  ;{{.*}} ctx 3
// CHECK-NEXT: goto -> B5 !B33
// CHECK:  B5
// CHECK-NEXT: rampret [obj ReturnSlot]  ;{{.*}} ctx 3
// CHECK-NEXT: goto -> B6
// CHECK:  B6
// CHECK-NEXT: call language Task::promise_type::initial_suspend [Local(__promise)] -> Temporary#1(MaterializeTemporaryExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: decl Temporary#1(MaterializeTemporaryExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: %3 = call language std::suspend_always::await_ready [Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}} ctx 4
// CHECK-NEXT: branch %3 -> B8 B7
// CHECK:  B7
// CHECK-NEXT: %4 = call language __builtin_coro_frame  ;{{.*}} ctx 4
// CHECK-NEXT: call language std::coroutine_handle<Task::promise_type>::from_address [%4] -> Temporary#2(CallExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: decl Temporary#2(CallExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: construct Temporary#3(ImplicitCastExpr) std::coroutine_handle<>::coroutine_handle [obj Temporary#2(CallExpr)]  ;{{.*}} ctx 4
// CHECK-NEXT: decl Temporary#3(ImplicitCastExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: call language std::suspend_always::await_suspend [Temporary#1(MaterializeTemporaryExpr), obj Temporary#3(ImplicitCastExpr)]  ;{{.*}} ctx 4
// CHECK-NEXT: suspend initial  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B8 ~B30
// CHECK:  B8
// CHECK-NEXT: call language std::suspend_always::await_resume [Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}} ctx 4
// CHECK-NEXT: ends [Temporary#1(MaterializeTemporaryExpr), maybe Temporary#2(CallExpr), maybe Temporary#3(ImplicitCastExpr)]  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B9
// CHECK:  B9
// CHECK-NEXT: construct Local(p).Field(a) D::D throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B10 !B25
// CHECK:  B10
// CHECK-NEXT: call direct mkAw -> Temporary#4(MaterializeTemporaryExpr) throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B11 !B25
// CHECK:  B11
// CHECK-NEXT: decl Temporary#4(MaterializeTemporaryExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: %5 = call language Aw::await_ready [Temporary#4(MaterializeTemporaryExpr)] throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B12 !B24
// CHECK:  B12
// CHECK-NEXT: branch %5 -> B15 B13
// CHECK:  B13
// CHECK-NEXT: %6 = call language __builtin_coro_frame  ;{{.*}} ctx 5
// CHECK-NEXT: call language std::coroutine_handle<Task::promise_type>::from_address [%6] -> Temporary#5(CallExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: decl Temporary#5(CallExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: construct Temporary#6(ImplicitCastExpr) std::coroutine_handle<>::coroutine_handle [obj Temporary#5(CallExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: decl Temporary#6(ImplicitCastExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: call language Aw::await_suspend [Temporary#4(MaterializeTemporaryExpr), obj Temporary#6(ImplicitCastExpr)] -> Temporary#7(MaterializeTemporaryExpr) throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B14 !B23
// CHECK:  B14
// CHECK-NEXT: decl Temporary#7(MaterializeTemporaryExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: %7 = call language std::coroutine_handle<>::address [Temporary#7(MaterializeTemporaryExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: suspend await  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B15 ~B22
// CHECK:  B15
// CHECK-NEXT: %8 = call language Aw::await_resume [Temporary#4(MaterializeTemporaryExpr)] throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B16 !B21
// CHECK:  B16
// CHECK-NEXT: store init Local(p).Field(b) [%8]  ;{{.*}} ctx 5
// CHECK-NEXT: construct Local(p).Field(c) D::D throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B17 !B20
// CHECK:  B17
// CHECK-NEXT: decl Local(p)  ;{{.*}} ctx 5
// CHECK-NEXT: ends [Temporary#4(MaterializeTemporaryExpr) Aw::~Aw, maybe Temporary#5(CallExpr), maybe Temporary#6(ImplicitCastExpr), maybe Temporary#7(MaterializeTemporaryExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: %9 = load Local(p).Field(b)  ;{{.*}} ctx 5
// CHECK-NEXT: call language Task::promise_type::return_value [Local(__promise), %9] throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B18 !B19
// CHECK:  B18
// CHECK-NEXT: coret  ;{{.*}} ctx 5
// CHECK-NEXT: ends [Local(p) D3::P::~P]  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B26
// CHECK:  B19
// CHECK-NEXT: unwound [Local(p)]  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B25
// CHECK:  B20
// CHECK-NEXT: unwound [Temporary#4(MaterializeTemporaryExpr), Temporary#5(CallExpr), Temporary#6(ImplicitCastExpr), Temporary#7(MaterializeTemporaryExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B25
// CHECK:  B21
// CHECK-NEXT: unwound [Temporary#4(MaterializeTemporaryExpr), Temporary#5(CallExpr), Temporary#6(ImplicitCastExpr), Temporary#7(MaterializeTemporaryExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B25
// CHECK:  B22
// CHECK-NEXT: ends destroying [Temporary#4(MaterializeTemporaryExpr) Aw::~Aw, Temporary#5(CallExpr), Temporary#6(ImplicitCastExpr), Temporary#7(MaterializeTemporaryExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B31
// CHECK:  B23
// CHECK-NEXT: unwound [Temporary#4(MaterializeTemporaryExpr), Temporary#5(CallExpr), Temporary#6(ImplicitCastExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B25
// CHECK:  B24
// CHECK-NEXT: unwound [Temporary#4(MaterializeTemporaryExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B25
// CHECK:  B25
// CHECK-NEXT: call language Task::promise_type::unhandled_exception [Local(__promise)] throws  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B26 !B35
// CHECK:  B26
// CHECK-NEXT: call language Task::promise_type::final_suspend [Local(__promise)] -> Temporary#8(MaterializeTemporaryExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: decl Temporary#8(MaterializeTemporaryExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: %10 = call language std::suspend_always::await_ready [Temporary#8(MaterializeTemporaryExpr)]  ;{{.*}} ctx 7
// CHECK-NEXT: branch %10 -> B28 B27
// CHECK:  B27
// CHECK-NEXT: %11 = call language __builtin_coro_frame  ;{{.*}} ctx 7
// CHECK-NEXT: call language std::coroutine_handle<Task::promise_type>::from_address [%11] -> Temporary#9(CallExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: decl Temporary#9(CallExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: construct Temporary#10(ImplicitCastExpr) std::coroutine_handle<>::coroutine_handle [obj Temporary#9(CallExpr)]  ;{{.*}} ctx 7
// CHECK-NEXT: decl Temporary#10(ImplicitCastExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: call language std::suspend_always::await_suspend [Temporary#8(MaterializeTemporaryExpr), obj Temporary#10(ImplicitCastExpr)]  ;{{.*}} ctx 7
// CHECK-NEXT: suspend final  ;{{.*}} ctx 7
// CHECK-NEXT: goto -> B28 ~B29
// CHECK:  B28
// CHECK-NEXT: call language std::suspend_always::await_resume [Temporary#8(MaterializeTemporaryExpr)]  ;{{.*}} ctx 7
// CHECK-NEXT: ends [Temporary#8(MaterializeTemporaryExpr), maybe Temporary#10(ImplicitCastExpr), maybe Temporary#9(CallExpr)]  ;{{.*}} ctx 7
// CHECK-NEXT: goto -> B31
// CHECK:  B29
// CHECK-NEXT: ends destroying [Temporary#10(ImplicitCastExpr), Temporary#8(MaterializeTemporaryExpr), Temporary#9(CallExpr)]  ;{{.*}} ctx 7
// CHECK-NEXT: goto -> B31
// CHECK:  B30
// CHECK-NEXT: ends destroying [Temporary#1(MaterializeTemporaryExpr), Temporary#2(CallExpr), Temporary#3(ImplicitCastExpr)]  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B31
// CHECK:  B31
// CHECK-NEXT: ends [Local(__promise) Task::promise_type::~promise_type]  ;{{.*}}
// CHECK-NEXT: goto -> B32
// CHECK:  B32
// CHECK-NEXT: %12 = call language __builtin_coro_frame  ;{{.*}} ctx 8
// CHECK-NEXT: %13 = call language __builtin_coro_free [%12]  ;{{.*}} ctx 8
// CHECK-NEXT: %14 = call language __builtin_coro_size  ;{{.*}} ctx 8
// CHECK-NEXT: call language operator delete [%13, %14]  ;{{.*}} ctx 8
// CHECK-NEXT: goto -> B34
// CHECK:  B33
// CHECK-NEXT: unwound [Local(__promise)]  ;{{.*}} ctx 3
// CHECK-NEXT: goto -> B35
Task c2() { Q q{D(), co_await mkAw()}; co_return q.b; }
// CHECK-LABEL: root D3::c2 function
// CHECK-NEXT: context 1 coroutine-part in 0
// CHECK-NEXT: context 2 coroutine-part in 0
// CHECK-NEXT: context 3 coroutine-part in 0
// CHECK-NEXT: context 4 coroutine-part in 0
// CHECK-NEXT: context 5 root in 0
// CHECK-NEXT: context 6 coroutine-part in 0
// CHECK-NEXT: context 7 coroutine-part in 0
// CHECK-NEXT: context 8 coroutine-part in 0
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = call language __builtin_coro_size  ;{{.*}} ctx 1
// CHECK-NEXT: %2 = call language operator new [%1] throws  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B2 !B36
// CHECK:  B2
// CHECK-NEXT: construct Local(__promise) Task::promise_type::promise_type throws  ;{{.*}} ctx 2
// CHECK-NEXT: goto -> B3 !B36
// CHECK:  B3
// CHECK-NEXT: decl frame Local(__promise)  ;{{.*}} ctx 2
// CHECK-NEXT: goto -> B4
// CHECK:  B4
// CHECK-NEXT: call language Task::promise_type::get_return_object [Local(__promise)] -> ReturnSlot throws  ;{{.*}} ctx 3
// CHECK-NEXT: goto -> B5 !B34
// CHECK:  B5
// CHECK-NEXT: rampret [obj ReturnSlot]  ;{{.*}} ctx 3
// CHECK-NEXT: goto -> B6
// CHECK:  B6
// CHECK-NEXT: call language Task::promise_type::initial_suspend [Local(__promise)] -> Temporary#1(MaterializeTemporaryExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: decl Temporary#1(MaterializeTemporaryExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: %3 = call language std::suspend_always::await_ready [Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}} ctx 4
// CHECK-NEXT: branch %3 -> B8 B7
// CHECK:  B7
// CHECK-NEXT: %4 = call language __builtin_coro_frame  ;{{.*}} ctx 4
// CHECK-NEXT: call language std::coroutine_handle<Task::promise_type>::from_address [%4] -> Temporary#2(CallExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: decl Temporary#2(CallExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: construct Temporary#3(ImplicitCastExpr) std::coroutine_handle<>::coroutine_handle [obj Temporary#2(CallExpr)]  ;{{.*}} ctx 4
// CHECK-NEXT: decl Temporary#3(ImplicitCastExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: call language std::suspend_always::await_suspend [Temporary#1(MaterializeTemporaryExpr), obj Temporary#3(ImplicitCastExpr)]  ;{{.*}} ctx 4
// CHECK-NEXT: suspend initial  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B8 ~B31
// CHECK:  B8
// CHECK-NEXT: call language std::suspend_always::await_resume [Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}} ctx 4
// CHECK-NEXT: ends [Temporary#1(MaterializeTemporaryExpr), maybe Temporary#2(CallExpr), maybe Temporary#3(ImplicitCastExpr)]  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B9
// CHECK:  B9
// CHECK-NEXT: construct Temporary#4(CXXBindTemporaryExpr) D::D throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B10 !B26
// CHECK:  B10
// CHECK-NEXT: decl Temporary#4(CXXBindTemporaryExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: call direct mkAw -> Temporary#5(MaterializeTemporaryExpr) throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B11 !B25
// CHECK:  B11
// CHECK-NEXT: decl Temporary#5(MaterializeTemporaryExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: %5 = call language Aw::await_ready [Temporary#5(MaterializeTemporaryExpr)] throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B12 !B24
// CHECK:  B12
// CHECK-NEXT: branch %5 -> B15 B13
// CHECK:  B13
// CHECK-NEXT: %6 = call language __builtin_coro_frame  ;{{.*}} ctx 5
// CHECK-NEXT: call language std::coroutine_handle<Task::promise_type>::from_address [%6] -> Temporary#6(CallExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: decl Temporary#6(CallExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: construct Temporary#7(ImplicitCastExpr) std::coroutine_handle<>::coroutine_handle [obj Temporary#6(CallExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: decl Temporary#7(ImplicitCastExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: call language Aw::await_suspend [Temporary#5(MaterializeTemporaryExpr), obj Temporary#7(ImplicitCastExpr)] -> Temporary#8(MaterializeTemporaryExpr) throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B14 !B23
// CHECK:  B14
// CHECK-NEXT: decl Temporary#8(MaterializeTemporaryExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: %7 = call language std::coroutine_handle<>::address [Temporary#8(MaterializeTemporaryExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: suspend await  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B15 ~B22
// CHECK:  B15
// CHECK-NEXT: %8 = call language Aw::await_resume [Temporary#5(MaterializeTemporaryExpr)] throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B16 !B21
// CHECK:  B16
// CHECK-NEXT: construct Local(q) D3::Q::Q [obj Temporary#4(CXXBindTemporaryExpr), %8] throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B17 !B20
// CHECK:  B17
// CHECK-NEXT: decl Local(q)  ;{{.*}} ctx 5
// CHECK-NEXT: ends [Temporary#4(CXXBindTemporaryExpr) D::~D, Temporary#5(MaterializeTemporaryExpr) Aw::~Aw, maybe Temporary#6(CallExpr), maybe Temporary#7(ImplicitCastExpr), maybe Temporary#8(MaterializeTemporaryExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: %9 = load Local(q).Field(b)  ;{{.*}} ctx 5
// CHECK-NEXT: call language Task::promise_type::return_value [Local(__promise), %9] throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B18 !B19
// CHECK:  B18
// CHECK-NEXT: coret  ;{{.*}} ctx 5
// CHECK-NEXT: ends [Local(q) D3::Q::~Q]  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B27
// CHECK:  B19
// CHECK-NEXT: unwound [Local(q)]  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B26
// CHECK:  B20
// CHECK-NEXT: unwound [Temporary#4(CXXBindTemporaryExpr), Temporary#5(MaterializeTemporaryExpr), Temporary#6(CallExpr), Temporary#7(ImplicitCastExpr), Temporary#8(MaterializeTemporaryExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B26
// CHECK:  B21
// CHECK-NEXT: unwound [Temporary#4(CXXBindTemporaryExpr), Temporary#5(MaterializeTemporaryExpr), Temporary#6(CallExpr), Temporary#7(ImplicitCastExpr), Temporary#8(MaterializeTemporaryExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B26
// CHECK:  B22
// CHECK-NEXT: ends destroying [Temporary#4(CXXBindTemporaryExpr) D::~D, Temporary#5(MaterializeTemporaryExpr) Aw::~Aw, Temporary#6(CallExpr), Temporary#7(ImplicitCastExpr), Temporary#8(MaterializeTemporaryExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B32
// CHECK:  B23
// CHECK-NEXT: unwound [Temporary#4(CXXBindTemporaryExpr), Temporary#5(MaterializeTemporaryExpr), Temporary#6(CallExpr), Temporary#7(ImplicitCastExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B26
// CHECK:  B24
// CHECK-NEXT: unwound [Temporary#4(CXXBindTemporaryExpr), Temporary#5(MaterializeTemporaryExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B26
// CHECK:  B25
// CHECK-NEXT: unwound [Temporary#4(CXXBindTemporaryExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B26
// CHECK:  B26
// CHECK-NEXT: call language Task::promise_type::unhandled_exception [Local(__promise)] throws  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B27 !B36
// CHECK:  B27
// CHECK-NEXT: call language Task::promise_type::final_suspend [Local(__promise)] -> Temporary#9(MaterializeTemporaryExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: decl Temporary#9(MaterializeTemporaryExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: %10 = call language std::suspend_always::await_ready [Temporary#9(MaterializeTemporaryExpr)]  ;{{.*}} ctx 7
// CHECK-NEXT: branch %10 -> B29 B28
// CHECK:  B28
// CHECK-NEXT: %11 = call language __builtin_coro_frame  ;{{.*}} ctx 7
// CHECK-NEXT: call language std::coroutine_handle<Task::promise_type>::from_address [%11] -> Temporary#10(CallExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: decl Temporary#10(CallExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: construct Temporary#11(ImplicitCastExpr) std::coroutine_handle<>::coroutine_handle [obj Temporary#10(CallExpr)]  ;{{.*}} ctx 7
// CHECK-NEXT: decl Temporary#11(ImplicitCastExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: call language std::suspend_always::await_suspend [Temporary#9(MaterializeTemporaryExpr), obj Temporary#11(ImplicitCastExpr)]  ;{{.*}} ctx 7
// CHECK-NEXT: suspend final  ;{{.*}} ctx 7
// CHECK-NEXT: goto -> B29 ~B30
// CHECK:  B29
// CHECK-NEXT: call language std::suspend_always::await_resume [Temporary#9(MaterializeTemporaryExpr)]  ;{{.*}} ctx 7
// CHECK-NEXT: ends [Temporary#9(MaterializeTemporaryExpr), maybe Temporary#10(CallExpr), maybe Temporary#11(ImplicitCastExpr)]  ;{{.*}} ctx 7
// CHECK-NEXT: goto -> B32
// CHECK:  B30
// CHECK-NEXT: ends destroying [Temporary#10(CallExpr), Temporary#11(ImplicitCastExpr), Temporary#9(MaterializeTemporaryExpr)]  ;{{.*}} ctx 7
// CHECK-NEXT: goto -> B32
// CHECK:  B31
// CHECK-NEXT: ends destroying [Temporary#1(MaterializeTemporaryExpr), Temporary#2(CallExpr), Temporary#3(ImplicitCastExpr)]  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B32
// CHECK:  B32
// CHECK-NEXT: ends [Local(__promise) Task::promise_type::~promise_type]  ;{{.*}}
// CHECK-NEXT: goto -> B33
// CHECK:  B33
// CHECK-NEXT: %12 = call language __builtin_coro_frame  ;{{.*}} ctx 8
// CHECK-NEXT: %13 = call language __builtin_coro_free [%12]  ;{{.*}} ctx 8
// CHECK-NEXT: %14 = call language __builtin_coro_size  ;{{.*}} ctx 8
// CHECK-NEXT: call language operator delete [%13, %14]  ;{{.*}} ctx 8
// CHECK-NEXT: goto -> B35
// CHECK:  B34
// CHECK-NEXT: unwound [Local(__promise)]  ;{{.*}} ctx 3
// CHECK-NEXT: goto -> B36
Task c3() { auto l = [x = D(), y = co_await mkAw()] { return y; }; co_return l(); }
// CHECK-LABEL: root D3::c3 function
// CHECK-NEXT: context 1 coroutine-part in 0
// CHECK-NEXT: context 2 coroutine-part in 0
// CHECK-NEXT: context 3 coroutine-part in 0
// CHECK-NEXT: context 4 coroutine-part in 0
// CHECK-NEXT: context 5 root in 0
// CHECK-NEXT: context 6 coroutine-part in 0
// CHECK-NEXT: context 7 coroutine-part in 0
// CHECK-NEXT: context 8 coroutine-part in 0
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = call language __builtin_coro_size  ;{{.*}} ctx 1
// CHECK-NEXT: %2 = call language operator new [%1] throws  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B2 !B35
// CHECK:  B2
// CHECK-NEXT: construct Local(__promise) Task::promise_type::promise_type throws  ;{{.*}} ctx 2
// CHECK-NEXT: goto -> B3 !B35
// CHECK:  B3
// CHECK-NEXT: decl frame Local(__promise)  ;{{.*}} ctx 2
// CHECK-NEXT: goto -> B4
// CHECK:  B4
// CHECK-NEXT: call language Task::promise_type::get_return_object [Local(__promise)] -> ReturnSlot throws  ;{{.*}} ctx 3
// CHECK-NEXT: goto -> B5 !B33
// CHECK:  B5
// CHECK-NEXT: rampret [obj ReturnSlot]  ;{{.*}} ctx 3
// CHECK-NEXT: goto -> B6
// CHECK:  B6
// CHECK-NEXT: call language Task::promise_type::initial_suspend [Local(__promise)] -> Temporary#1(MaterializeTemporaryExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: decl Temporary#1(MaterializeTemporaryExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: %3 = call language std::suspend_always::await_ready [Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}} ctx 4
// CHECK-NEXT: branch %3 -> B8 B7
// CHECK:  B7
// CHECK-NEXT: %4 = call language __builtin_coro_frame  ;{{.*}} ctx 4
// CHECK-NEXT: call language std::coroutine_handle<Task::promise_type>::from_address [%4] -> Temporary#2(CallExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: decl Temporary#2(CallExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: construct Temporary#3(ImplicitCastExpr) std::coroutine_handle<>::coroutine_handle [obj Temporary#2(CallExpr)]  ;{{.*}} ctx 4
// CHECK-NEXT: decl Temporary#3(ImplicitCastExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: call language std::suspend_always::await_suspend [Temporary#1(MaterializeTemporaryExpr), obj Temporary#3(ImplicitCastExpr)]  ;{{.*}} ctx 4
// CHECK-NEXT: suspend initial  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B8 ~B30
// CHECK:  B8
// CHECK-NEXT: call language std::suspend_always::await_resume [Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}} ctx 4
// CHECK-NEXT: ends [Temporary#1(MaterializeTemporaryExpr), maybe Temporary#2(CallExpr), maybe Temporary#3(ImplicitCastExpr)]  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B9
// CHECK:  B9
// CHECK-NEXT: construct Local(l).Field(x) D::D throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B10 !B25
// CHECK:  B10
// CHECK-NEXT: call direct mkAw -> Temporary#4(MaterializeTemporaryExpr) throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B11 !B25
// CHECK:  B11
// CHECK-NEXT: decl Temporary#4(MaterializeTemporaryExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: %5 = call language Aw::await_ready [Temporary#4(MaterializeTemporaryExpr)] throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B12 !B24
// CHECK:  B12
// CHECK-NEXT: branch %5 -> B15 B13
// CHECK:  B13
// CHECK-NEXT: %6 = call language __builtin_coro_frame  ;{{.*}} ctx 5
// CHECK-NEXT: call language std::coroutine_handle<Task::promise_type>::from_address [%6] -> Temporary#5(CallExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: decl Temporary#5(CallExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: construct Temporary#6(ImplicitCastExpr) std::coroutine_handle<>::coroutine_handle [obj Temporary#5(CallExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: decl Temporary#6(ImplicitCastExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: call language Aw::await_suspend [Temporary#4(MaterializeTemporaryExpr), obj Temporary#6(ImplicitCastExpr)] -> Temporary#7(MaterializeTemporaryExpr) throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B14 !B23
// CHECK:  B14
// CHECK-NEXT: decl Temporary#7(MaterializeTemporaryExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: %7 = call language std::coroutine_handle<>::address [Temporary#7(MaterializeTemporaryExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: suspend await  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B15 ~B22
// CHECK:  B15
// CHECK-NEXT: %8 = call language Aw::await_resume [Temporary#4(MaterializeTemporaryExpr)] throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B16 !B21
// CHECK:  B16
// CHECK-NEXT: store init Local(l).Field(y) [%8]  ;{{.*}} ctx 5
// CHECK-NEXT: mkclosure leaves Local(l) <anonymous>  ;{{.*}} ctx 5
// CHECK-NEXT: decl Local(l)  ;{{.*}} ctx 5
// CHECK-NEXT: ends [Temporary#4(MaterializeTemporaryExpr) Aw::~Aw, maybe Temporary#5(CallExpr), maybe Temporary#6(ImplicitCastExpr), maybe Temporary#7(MaterializeTemporaryExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: %9 = call direct D3::c3()::(lambda)::operator() [Local(l)] throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B17 !B20
// CHECK:  B17
// CHECK-NEXT: call language Task::promise_type::return_value [Local(__promise), %9] throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B18 !B19
// CHECK:  B18
// CHECK-NEXT: coret  ;{{.*}} ctx 5
// CHECK-NEXT: ends [Local(l) D3::c3()::(lambda)::~(lambda at {{.*}})]  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B26
// CHECK:  B19
// CHECK-NEXT: unwound [Local(l)]  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B25
// CHECK:  B20
// CHECK-NEXT: unwound [Local(l)]  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B25
// CHECK:  B21
// CHECK-NEXT: unwound [Temporary#4(MaterializeTemporaryExpr), Temporary#5(CallExpr), Temporary#6(ImplicitCastExpr), Temporary#7(MaterializeTemporaryExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B25
// CHECK:  B22
// CHECK-NEXT: ends destroying [Temporary#4(MaterializeTemporaryExpr) Aw::~Aw, Temporary#5(CallExpr), Temporary#6(ImplicitCastExpr), Temporary#7(MaterializeTemporaryExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B31
// CHECK:  B23
// CHECK-NEXT: unwound [Temporary#4(MaterializeTemporaryExpr), Temporary#5(CallExpr), Temporary#6(ImplicitCastExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B25
// CHECK:  B24
// CHECK-NEXT: unwound [Temporary#4(MaterializeTemporaryExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B25
// CHECK:  B25
// CHECK-NEXT: call language Task::promise_type::unhandled_exception [Local(__promise)] throws  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B26 !B35
// CHECK:  B26
// CHECK-NEXT: call language Task::promise_type::final_suspend [Local(__promise)] -> Temporary#8(MaterializeTemporaryExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: decl Temporary#8(MaterializeTemporaryExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: %10 = call language std::suspend_always::await_ready [Temporary#8(MaterializeTemporaryExpr)]  ;{{.*}} ctx 7
// CHECK-NEXT: branch %10 -> B28 B27
// CHECK:  B27
// CHECK-NEXT: %11 = call language __builtin_coro_frame  ;{{.*}} ctx 7
// CHECK-NEXT: call language std::coroutine_handle<Task::promise_type>::from_address [%11] -> Temporary#9(CallExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: decl Temporary#9(CallExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: construct Temporary#10(ImplicitCastExpr) std::coroutine_handle<>::coroutine_handle [obj Temporary#9(CallExpr)]  ;{{.*}} ctx 7
// CHECK-NEXT: decl Temporary#10(ImplicitCastExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: call language std::suspend_always::await_suspend [Temporary#8(MaterializeTemporaryExpr), obj Temporary#10(ImplicitCastExpr)]  ;{{.*}} ctx 7
// CHECK-NEXT: suspend final  ;{{.*}} ctx 7
// CHECK-NEXT: goto -> B28 ~B29
// CHECK:  B28
// CHECK-NEXT: call language std::suspend_always::await_resume [Temporary#8(MaterializeTemporaryExpr)]  ;{{.*}} ctx 7
// CHECK-NEXT: ends [Temporary#8(MaterializeTemporaryExpr), maybe Temporary#10(ImplicitCastExpr), maybe Temporary#9(CallExpr)]  ;{{.*}} ctx 7
// CHECK-NEXT: goto -> B31
// CHECK:  B29
// CHECK-NEXT: ends destroying [Temporary#10(ImplicitCastExpr), Temporary#8(MaterializeTemporaryExpr), Temporary#9(CallExpr)]  ;{{.*}} ctx 7
// CHECK-NEXT: goto -> B31
// CHECK:  B30
// CHECK-NEXT: ends destroying [Temporary#1(MaterializeTemporaryExpr), Temporary#2(CallExpr), Temporary#3(ImplicitCastExpr)]  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B31
// CHECK:  B31
// CHECK-NEXT: ends [Local(__promise) Task::promise_type::~promise_type]  ;{{.*}}
// CHECK-NEXT: goto -> B32
// CHECK:  B32
// CHECK-NEXT: %12 = call language __builtin_coro_frame  ;{{.*}} ctx 8
// CHECK-NEXT: %13 = call language __builtin_coro_free [%12]  ;{{.*}} ctx 8
// CHECK-NEXT: %14 = call language __builtin_coro_size  ;{{.*}} ctx 8
// CHECK-NEXT: call language operator delete [%13, %14]  ;{{.*}} ctx 8
// CHECK-NEXT: goto -> B34
// CHECK:  B33
// CHECK-NEXT: unwound [Local(__promise)]  ;{{.*}} ctx 3
// CHECK-NEXT: goto -> B35
// CHECK-LABEL: root D3::c3()::(lambda)::operator() lambda
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load This.Field(y)  ;{{.*}}
// CHECK-NEXT: ret [%1]  ;{{.*}}
// CHECK-NEXT: goto -> B2
// CHECK-LABEL: root D3::c3()::(lambda)::~(lambda at {{.*}}) function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: ends [This.Field(x) D::~D]  ;{{.*}}
// CHECK-NEXT: goto -> B2
} // namespace D3

// D5: the calls written in an operand are `direct` / those clang makes
// (`await_transform`, `operator co_await`, the awaiter's, `yield_value`) are
// `language`, whether the awaiter has a destructor (Aw) or not (Plain).
namespace D5 {
Aw mkAw(int);
Plain mkPlain(int);
Awaitable mkA(int);
int h(int);
int *ptr(int);
Task c1() { co_await mkAw(h(1)); co_await mkPlain(h(2)); co_await mkA(h(3)); co_return 0; }
// CHECK-LABEL: root D5::c1 function
// CHECK-NEXT: context 1 coroutine-part in 0
// CHECK-NEXT: context 2 coroutine-part in 0
// CHECK-NEXT: context 3 coroutine-part in 0
// CHECK-NEXT: context 4 coroutine-part in 0
// CHECK-NEXT: context 5 root in 0
// CHECK-NEXT: context 6 coroutine-part in 0
// CHECK-NEXT: context 7 coroutine-part in 0
// CHECK-NEXT: context 8 coroutine-part in 0
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = call language __builtin_coro_size  ;{{.*}} ctx 1
// CHECK-NEXT: %2 = call language operator new [%1] throws  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B2 !B56
// CHECK:  B2
// CHECK-NEXT: construct Local(__promise) Task::promise_type::promise_type throws  ;{{.*}} ctx 2
// CHECK-NEXT: goto -> B3 !B56
// CHECK:  B3
// CHECK-NEXT: decl frame Local(__promise)  ;{{.*}} ctx 2
// CHECK-NEXT: goto -> B4
// CHECK:  B4
// CHECK-NEXT: call language Task::promise_type::get_return_object [Local(__promise)] -> ReturnSlot throws  ;{{.*}} ctx 3
// CHECK-NEXT: goto -> B5 !B54
// CHECK:  B5
// CHECK-NEXT: rampret [obj ReturnSlot]  ;{{.*}} ctx 3
// CHECK-NEXT: goto -> B6
// CHECK:  B6
// CHECK-NEXT: call language Task::promise_type::initial_suspend [Local(__promise)] -> Temporary#1(MaterializeTemporaryExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: decl Temporary#1(MaterializeTemporaryExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: %3 = call language std::suspend_always::await_ready [Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}} ctx 4
// CHECK-NEXT: branch %3 -> B8 B7
// CHECK:  B7
// CHECK-NEXT: %4 = call language __builtin_coro_frame  ;{{.*}} ctx 4
// CHECK-NEXT: call language std::coroutine_handle<Task::promise_type>::from_address [%4] -> Temporary#2(CallExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: decl Temporary#2(CallExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: construct Temporary#3(ImplicitCastExpr) std::coroutine_handle<>::coroutine_handle [obj Temporary#2(CallExpr)]  ;{{.*}} ctx 4
// CHECK-NEXT: decl Temporary#3(ImplicitCastExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: call language std::suspend_always::await_suspend [Temporary#1(MaterializeTemporaryExpr), obj Temporary#3(ImplicitCastExpr)]  ;{{.*}} ctx 4
// CHECK-NEXT: suspend initial  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B8 ~B51
// CHECK:  B8
// CHECK-NEXT: call language std::suspend_always::await_resume [Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}} ctx 4
// CHECK-NEXT: ends [Temporary#1(MaterializeTemporaryExpr), maybe Temporary#2(CallExpr), maybe Temporary#3(ImplicitCastExpr)]  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B9
// CHECK:  B9
// CHECK-NEXT: %5 = call direct D5::h [num] throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B10 !B46
// CHECK:  B10
// CHECK-NEXT: call direct D5::mkAw [%5] -> Temporary#4(MaterializeTemporaryExpr) throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B11 !B46
// CHECK:  B11
// CHECK-NEXT: decl Temporary#4(MaterializeTemporaryExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: %6 = call language Aw::await_ready [Temporary#4(MaterializeTemporaryExpr)] throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B12 !B45
// CHECK:  B12
// CHECK-NEXT: branch %6 -> B15 B13
// CHECK:  B13
// CHECK-NEXT: %7 = call language __builtin_coro_frame  ;{{.*}} ctx 5
// CHECK-NEXT: call language std::coroutine_handle<Task::promise_type>::from_address [%7] -> Temporary#5(CallExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: decl Temporary#5(CallExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: construct Temporary#6(ImplicitCastExpr) std::coroutine_handle<>::coroutine_handle [obj Temporary#5(CallExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: decl Temporary#6(ImplicitCastExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: call language Aw::await_suspend [Temporary#4(MaterializeTemporaryExpr), obj Temporary#6(ImplicitCastExpr)] -> Temporary#7(MaterializeTemporaryExpr) throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B14 !B44
// CHECK:  B14
// CHECK-NEXT: decl Temporary#7(MaterializeTemporaryExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: %8 = call language std::coroutine_handle<>::address [Temporary#7(MaterializeTemporaryExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: suspend await  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B15 ~B43
// CHECK:  B15
// CHECK-NEXT: %9 = call language Aw::await_resume [Temporary#4(MaterializeTemporaryExpr)] throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B16 !B42
// CHECK:  B16
// CHECK-NEXT: ends [Temporary#4(MaterializeTemporaryExpr) Aw::~Aw, maybe Temporary#5(CallExpr), maybe Temporary#6(ImplicitCastExpr), maybe Temporary#7(MaterializeTemporaryExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: %10 = call direct D5::h [num] throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B17 !B46
// CHECK:  B17
// CHECK-NEXT: call direct D5::mkPlain [%10] -> Temporary#8(MaterializeTemporaryExpr) throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B18 !B46
// CHECK:  B18
// CHECK-NEXT: decl Temporary#8(MaterializeTemporaryExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: %11 = call language Plain::await_ready [Temporary#8(MaterializeTemporaryExpr)] throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B19 !B41
// CHECK:  B19
// CHECK-NEXT: branch %11 -> B22 B20
// CHECK:  B20
// CHECK-NEXT: %12 = call language __builtin_coro_frame  ;{{.*}} ctx 5
// CHECK-NEXT: call language std::coroutine_handle<Task::promise_type>::from_address [%12] -> Temporary#9(CallExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: decl Temporary#9(CallExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: construct Temporary#10(ImplicitCastExpr) std::coroutine_handle<>::coroutine_handle [obj Temporary#9(CallExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: decl Temporary#10(ImplicitCastExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: call language Plain::await_suspend [Temporary#8(MaterializeTemporaryExpr), obj Temporary#10(ImplicitCastExpr)] throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B21 !B40
// CHECK:  B21
// CHECK-NEXT: suspend await  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B22 ~B39
// CHECK:  B22
// CHECK-NEXT: %13 = call language Plain::await_resume [Temporary#8(MaterializeTemporaryExpr)] throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B23 !B38
// CHECK:  B23
// CHECK-NEXT: ends [Temporary#8(MaterializeTemporaryExpr), maybe Temporary#10(ImplicitCastExpr), maybe Temporary#9(CallExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: %14 = call direct D5::h [num] throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B24 !B46
// CHECK:  B24
// CHECK-NEXT: call direct D5::mkA [%14] -> Temporary#11(MaterializeTemporaryExpr) throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B25 !B46
// CHECK:  B25
// CHECK-NEXT: decl Temporary#11(MaterializeTemporaryExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: call language Awaitable::operator co_await [Temporary#11(MaterializeTemporaryExpr)] -> Temporary#12(MaterializeTemporaryExpr) throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B26 !B37
// CHECK:  B26
// CHECK-NEXT: decl Temporary#12(MaterializeTemporaryExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: %15 = call language Aw::await_ready [Temporary#12(MaterializeTemporaryExpr)] throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B27 !B36
// CHECK:  B27
// CHECK-NEXT: branch %15 -> B30 B28
// CHECK:  B28
// CHECK-NEXT: %16 = call language __builtin_coro_frame  ;{{.*}} ctx 5
// CHECK-NEXT: call language std::coroutine_handle<Task::promise_type>::from_address [%16] -> Temporary#13(CallExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: decl Temporary#13(CallExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: construct Temporary#14(ImplicitCastExpr) std::coroutine_handle<>::coroutine_handle [obj Temporary#13(CallExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: decl Temporary#14(ImplicitCastExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: call language Aw::await_suspend [Temporary#12(MaterializeTemporaryExpr), obj Temporary#14(ImplicitCastExpr)] -> Temporary#15(MaterializeTemporaryExpr) throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B29 !B35
// CHECK:  B29
// CHECK-NEXT: decl Temporary#15(MaterializeTemporaryExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: %17 = call language std::coroutine_handle<>::address [Temporary#15(MaterializeTemporaryExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: suspend await  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B30 ~B34
// CHECK:  B30
// CHECK-NEXT: %18 = call language Aw::await_resume [Temporary#12(MaterializeTemporaryExpr)] throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B31 !B33
// CHECK:  B31
// CHECK-NEXT: ends [Temporary#11(MaterializeTemporaryExpr), Temporary#12(MaterializeTemporaryExpr) Aw::~Aw, maybe Temporary#13(CallExpr), maybe Temporary#14(ImplicitCastExpr), maybe Temporary#15(MaterializeTemporaryExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: call language Task::promise_type::return_value [Local(__promise), num] throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B32 !B46
// CHECK:  B32
// CHECK-NEXT: coret  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B47
// CHECK:  B33
// CHECK-NEXT: unwound [Temporary#11(MaterializeTemporaryExpr), Temporary#12(MaterializeTemporaryExpr), Temporary#13(CallExpr), Temporary#14(ImplicitCastExpr), Temporary#15(MaterializeTemporaryExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B46
// CHECK:  B34
// CHECK-NEXT: ends destroying [Temporary#11(MaterializeTemporaryExpr), Temporary#12(MaterializeTemporaryExpr) Aw::~Aw, Temporary#13(CallExpr), Temporary#14(ImplicitCastExpr), Temporary#15(MaterializeTemporaryExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B52
// CHECK:  B35
// CHECK-NEXT: unwound [Temporary#11(MaterializeTemporaryExpr), Temporary#12(MaterializeTemporaryExpr), Temporary#13(CallExpr), Temporary#14(ImplicitCastExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B46
// CHECK:  B36
// CHECK-NEXT: unwound [Temporary#11(MaterializeTemporaryExpr), Temporary#12(MaterializeTemporaryExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B46
// CHECK:  B37
// CHECK-NEXT: unwound [Temporary#11(MaterializeTemporaryExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B46
// CHECK:  B38
// CHECK-NEXT: unwound [Temporary#10(ImplicitCastExpr), Temporary#8(MaterializeTemporaryExpr), Temporary#9(CallExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B46
// CHECK:  B39
// CHECK-NEXT: ends destroying [Temporary#10(ImplicitCastExpr), Temporary#8(MaterializeTemporaryExpr), Temporary#9(CallExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B52
// CHECK:  B40
// CHECK-NEXT: unwound [Temporary#10(ImplicitCastExpr), Temporary#8(MaterializeTemporaryExpr), Temporary#9(CallExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B46
// CHECK:  B41
// CHECK-NEXT: unwound [Temporary#8(MaterializeTemporaryExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B46
// CHECK:  B42
// CHECK-NEXT: unwound [Temporary#4(MaterializeTemporaryExpr), Temporary#5(CallExpr), Temporary#6(ImplicitCastExpr), Temporary#7(MaterializeTemporaryExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B46
// CHECK:  B43
// CHECK-NEXT: ends destroying [Temporary#4(MaterializeTemporaryExpr) Aw::~Aw, Temporary#5(CallExpr), Temporary#6(ImplicitCastExpr), Temporary#7(MaterializeTemporaryExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B52
// CHECK:  B44
// CHECK-NEXT: unwound [Temporary#4(MaterializeTemporaryExpr), Temporary#5(CallExpr), Temporary#6(ImplicitCastExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B46
// CHECK:  B45
// CHECK-NEXT: unwound [Temporary#4(MaterializeTemporaryExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B46
// CHECK:  B46
// CHECK-NEXT: call language Task::promise_type::unhandled_exception [Local(__promise)] throws  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B47 !B56
// CHECK:  B47
// CHECK-NEXT: call language Task::promise_type::final_suspend [Local(__promise)] -> Temporary#16(MaterializeTemporaryExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: decl Temporary#16(MaterializeTemporaryExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: %19 = call language std::suspend_always::await_ready [Temporary#16(MaterializeTemporaryExpr)]  ;{{.*}} ctx 7
// CHECK-NEXT: branch %19 -> B49 B48
// CHECK:  B48
// CHECK-NEXT: %20 = call language __builtin_coro_frame  ;{{.*}} ctx 7
// CHECK-NEXT: call language std::coroutine_handle<Task::promise_type>::from_address [%20] -> Temporary#17(CallExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: decl Temporary#17(CallExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: construct Temporary#18(ImplicitCastExpr) std::coroutine_handle<>::coroutine_handle [obj Temporary#17(CallExpr)]  ;{{.*}} ctx 7
// CHECK-NEXT: decl Temporary#18(ImplicitCastExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: call language std::suspend_always::await_suspend [Temporary#16(MaterializeTemporaryExpr), obj Temporary#18(ImplicitCastExpr)]  ;{{.*}} ctx 7
// CHECK-NEXT: suspend final  ;{{.*}} ctx 7
// CHECK-NEXT: goto -> B49 ~B50
// CHECK:  B49
// CHECK-NEXT: call language std::suspend_always::await_resume [Temporary#16(MaterializeTemporaryExpr)]  ;{{.*}} ctx 7
// CHECK-NEXT: ends [Temporary#16(MaterializeTemporaryExpr), maybe Temporary#17(CallExpr), maybe Temporary#18(ImplicitCastExpr)]  ;{{.*}} ctx 7
// CHECK-NEXT: goto -> B52
// CHECK:  B50
// CHECK-NEXT: ends destroying [Temporary#16(MaterializeTemporaryExpr), Temporary#17(CallExpr), Temporary#18(ImplicitCastExpr)]  ;{{.*}} ctx 7
// CHECK-NEXT: goto -> B52
// CHECK:  B51
// CHECK-NEXT: ends destroying [Temporary#1(MaterializeTemporaryExpr), Temporary#2(CallExpr), Temporary#3(ImplicitCastExpr)]  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B52
// CHECK:  B52
// CHECK-NEXT: ends [Local(__promise) Task::promise_type::~promise_type]  ;{{.*}}
// CHECK-NEXT: goto -> B53
// CHECK:  B53
// CHECK-NEXT: %21 = call language __builtin_coro_frame  ;{{.*}} ctx 8
// CHECK-NEXT: %22 = call language __builtin_coro_free [%21]  ;{{.*}} ctx 8
// CHECK-NEXT: %23 = call language __builtin_coro_size  ;{{.*}} ctx 8
// CHECK-NEXT: call language operator delete [%22, %23]  ;{{.*}} ctx 8
// CHECK-NEXT: goto -> B55
// CHECK:  B54
// CHECK-NEXT: unwound [Local(__promise)]  ;{{.*}} ctx 3
// CHECK-NEXT: goto -> B56
Task c2() { co_yield ptr(h(4)); co_return 0; }
// CHECK-LABEL: root D5::c2 function
// CHECK-NEXT: context 1 coroutine-part in 0
// CHECK-NEXT: context 2 coroutine-part in 0
// CHECK-NEXT: context 3 coroutine-part in 0
// CHECK-NEXT: context 4 coroutine-part in 0
// CHECK-NEXT: context 5 root in 0
// CHECK-NEXT: context 6 coroutine-part in 0
// CHECK-NEXT: context 7 coroutine-part in 0
// CHECK-NEXT: context 8 coroutine-part in 0
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = call language __builtin_coro_size  ;{{.*}} ctx 1
// CHECK-NEXT: %2 = call language operator new [%1] throws  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B2 !B33
// CHECK:  B2
// CHECK-NEXT: construct Local(__promise) Task::promise_type::promise_type throws  ;{{.*}} ctx 2
// CHECK-NEXT: goto -> B3 !B33
// CHECK:  B3
// CHECK-NEXT: decl frame Local(__promise)  ;{{.*}} ctx 2
// CHECK-NEXT: goto -> B4
// CHECK:  B4
// CHECK-NEXT: call language Task::promise_type::get_return_object [Local(__promise)] -> ReturnSlot throws  ;{{.*}} ctx 3
// CHECK-NEXT: goto -> B5 !B31
// CHECK:  B5
// CHECK-NEXT: rampret [obj ReturnSlot]  ;{{.*}} ctx 3
// CHECK-NEXT: goto -> B6
// CHECK:  B6
// CHECK-NEXT: call language Task::promise_type::initial_suspend [Local(__promise)] -> Temporary#1(MaterializeTemporaryExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: decl Temporary#1(MaterializeTemporaryExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: %3 = call language std::suspend_always::await_ready [Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}} ctx 4
// CHECK-NEXT: branch %3 -> B8 B7
// CHECK:  B7
// CHECK-NEXT: %4 = call language __builtin_coro_frame  ;{{.*}} ctx 4
// CHECK-NEXT: call language std::coroutine_handle<Task::promise_type>::from_address [%4] -> Temporary#2(CallExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: decl Temporary#2(CallExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: construct Temporary#3(ImplicitCastExpr) std::coroutine_handle<>::coroutine_handle [obj Temporary#2(CallExpr)]  ;{{.*}} ctx 4
// CHECK-NEXT: decl Temporary#3(ImplicitCastExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: call language std::suspend_always::await_suspend [Temporary#1(MaterializeTemporaryExpr), obj Temporary#3(ImplicitCastExpr)]  ;{{.*}} ctx 4
// CHECK-NEXT: suspend initial  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B8 ~B28
// CHECK:  B8
// CHECK-NEXT: call language std::suspend_always::await_resume [Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}} ctx 4
// CHECK-NEXT: ends [Temporary#1(MaterializeTemporaryExpr), maybe Temporary#2(CallExpr), maybe Temporary#3(ImplicitCastExpr)]  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B9
// CHECK:  B9
// CHECK-NEXT: %5 = call direct D5::h [num] throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B10 !B23
// CHECK:  B10
// CHECK-NEXT: %6 = call direct D5::ptr [%5] throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B11 !B23
// CHECK:  B11
// CHECK-NEXT: call language Task::promise_type::yield_value [Local(__promise), %6] -> Temporary#4(MaterializeTemporaryExpr) throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B12 !B23
// CHECK:  B12
// CHECK-NEXT: decl Temporary#4(MaterializeTemporaryExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: %7 = call language Plain::await_ready [Temporary#4(MaterializeTemporaryExpr)] throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B13 !B22
// CHECK:  B13
// CHECK-NEXT: branch %7 -> B16 B14
// CHECK:  B14
// CHECK-NEXT: %8 = call language __builtin_coro_frame  ;{{.*}} ctx 5
// CHECK-NEXT: call language std::coroutine_handle<Task::promise_type>::from_address [%8] -> Temporary#5(CallExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: decl Temporary#5(CallExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: construct Temporary#6(ImplicitCastExpr) std::coroutine_handle<>::coroutine_handle [obj Temporary#5(CallExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: decl Temporary#6(ImplicitCastExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: call language Plain::await_suspend [Temporary#4(MaterializeTemporaryExpr), obj Temporary#6(ImplicitCastExpr)] throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B15 !B21
// CHECK:  B15
// CHECK-NEXT: suspend yield  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B16 ~B20
// CHECK:  B16
// CHECK-NEXT: %9 = call language Plain::await_resume [Temporary#4(MaterializeTemporaryExpr)] throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B17 !B19
// CHECK:  B17
// CHECK-NEXT: ends [Temporary#4(MaterializeTemporaryExpr), maybe Temporary#5(CallExpr), maybe Temporary#6(ImplicitCastExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: call language Task::promise_type::return_value [Local(__promise), num] throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B18 !B23
// CHECK:  B18
// CHECK-NEXT: coret  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B24
// CHECK:  B19
// CHECK-NEXT: unwound [Temporary#4(MaterializeTemporaryExpr), Temporary#5(CallExpr), Temporary#6(ImplicitCastExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B23
// CHECK:  B20
// CHECK-NEXT: ends destroying [Temporary#4(MaterializeTemporaryExpr), Temporary#5(CallExpr), Temporary#6(ImplicitCastExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B29
// CHECK:  B21
// CHECK-NEXT: unwound [Temporary#4(MaterializeTemporaryExpr), Temporary#5(CallExpr), Temporary#6(ImplicitCastExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B23
// CHECK:  B22
// CHECK-NEXT: unwound [Temporary#4(MaterializeTemporaryExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B23
// CHECK:  B23
// CHECK-NEXT: call language Task::promise_type::unhandled_exception [Local(__promise)] throws  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B24 !B33
// CHECK:  B24
// CHECK-NEXT: call language Task::promise_type::final_suspend [Local(__promise)] -> Temporary#7(MaterializeTemporaryExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: decl Temporary#7(MaterializeTemporaryExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: %10 = call language std::suspend_always::await_ready [Temporary#7(MaterializeTemporaryExpr)]  ;{{.*}} ctx 7
// CHECK-NEXT: branch %10 -> B26 B25
// CHECK:  B25
// CHECK-NEXT: %11 = call language __builtin_coro_frame  ;{{.*}} ctx 7
// CHECK-NEXT: call language std::coroutine_handle<Task::promise_type>::from_address [%11] -> Temporary#8(CallExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: decl Temporary#8(CallExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: construct Temporary#9(ImplicitCastExpr) std::coroutine_handle<>::coroutine_handle [obj Temporary#8(CallExpr)]  ;{{.*}} ctx 7
// CHECK-NEXT: decl Temporary#9(ImplicitCastExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: call language std::suspend_always::await_suspend [Temporary#7(MaterializeTemporaryExpr), obj Temporary#9(ImplicitCastExpr)]  ;{{.*}} ctx 7
// CHECK-NEXT: suspend final  ;{{.*}} ctx 7
// CHECK-NEXT: goto -> B26 ~B27
// CHECK:  B26
// CHECK-NEXT: call language std::suspend_always::await_resume [Temporary#7(MaterializeTemporaryExpr)]  ;{{.*}} ctx 7
// CHECK-NEXT: ends [Temporary#7(MaterializeTemporaryExpr), maybe Temporary#8(CallExpr), maybe Temporary#9(ImplicitCastExpr)]  ;{{.*}} ctx 7
// CHECK-NEXT: goto -> B29
// CHECK:  B27
// CHECK-NEXT: ends destroying [Temporary#7(MaterializeTemporaryExpr), Temporary#8(CallExpr), Temporary#9(ImplicitCastExpr)]  ;{{.*}} ctx 7
// CHECK-NEXT: goto -> B29
// CHECK:  B28
// CHECK-NEXT: ends destroying [Temporary#1(MaterializeTemporaryExpr), Temporary#2(CallExpr), Temporary#3(ImplicitCastExpr)]  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B29
// CHECK:  B29
// CHECK-NEXT: ends [Local(__promise) Task::promise_type::~promise_type]  ;{{.*}}
// CHECK-NEXT: goto -> B30
// CHECK:  B30
// CHECK-NEXT: %12 = call language __builtin_coro_frame  ;{{.*}} ctx 8
// CHECK-NEXT: %13 = call language __builtin_coro_free [%12]  ;{{.*}} ctx 8
// CHECK-NEXT: %14 = call language __builtin_coro_size  ;{{.*}} ctx 8
// CHECK-NEXT: call language operator delete [%13, %14]  ;{{.*}} ctx 8
// CHECK-NEXT: goto -> B32
// CHECK:  B31
// CHECK-NEXT: unwound [Local(__promise)]  ;{{.*}} ctx 3
// CHECK-NEXT: goto -> B33
} // namespace D5

// D6: a built-in `<=>` makes its result object / a constructor does.
namespace D6 {
std::weak_ordering f1() { return g() <=> 0; }
// CHECK-LABEL: root D6::f1 function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = call direct g throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B6
// CHECK:  B2
// CHECK-NEXT: %2 = compute [%1, num]  ;{{.*}}
// CHECK-NEXT: store init Temporary#1(BinaryOperator) [%2]  ;{{.*}}
// CHECK-NEXT: decl Temporary#1(BinaryOperator)  ;{{.*}}
// CHECK-NEXT: construct ReturnSlot std::weak_ordering::weak_ordering [obj Temporary#1(BinaryOperator)] throws  ;{{.*}}
// CHECK-NEXT: goto -> B3 !B4
// CHECK:  B3
// CHECK-NEXT: ret [obj ReturnSlot]  ;{{.*}}
// CHECK-NEXT: ends [Temporary#1(BinaryOperator)]  ;{{.*}}
// CHECK-NEXT: goto -> B5
// CHECK:  B4
// CHECK-NEXT: unwound [Temporary#1(BinaryOperator)]  ;{{.*}}
// CHECK-NEXT: goto -> B6
bool f2(int a) { return (a <=> 0).v < 0; }
// CHECK-LABEL: root D6::f2 function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(a) a  ;{{.*}}
// CHECK-NEXT: decl Local(a)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(a)  ;{{.*}}
// CHECK-NEXT: %2 = compute [%1, num]  ;{{.*}}
// CHECK-NEXT: store init Temporary#1(MaterializeTemporaryExpr) [%2]  ;{{.*}}
// CHECK-NEXT: decl Temporary#1(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: %3 = load Temporary#1(MaterializeTemporaryExpr).Field(v)  ;{{.*}}
// CHECK-NEXT: %4 = compute [%3, num]  ;{{.*}}
// CHECK-NEXT: ret [%4]  ;{{.*}}
// CHECK-NEXT: ends [Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}}
// CHECK-NEXT: goto -> B2
bool f3(int a) { return std::strong_ordering(a).v < 0; }
// CHECK-LABEL: root D6::f3 function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(a) a  ;{{.*}}
// CHECK-NEXT: decl Local(a)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(a)  ;{{.*}}
// CHECK-NEXT: construct Temporary#1(MaterializeTemporaryExpr) std::strong_ordering::strong_ordering [%1] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B4
// CHECK:  B2
// CHECK-NEXT: decl Temporary#1(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: %2 = load Temporary#1(MaterializeTemporaryExpr).Field(v)  ;{{.*}}
// CHECK-NEXT: %3 = compute [%2, num]  ;{{.*}}
// CHECK-NEXT: ret [%3]  ;{{.*}}
// CHECK-NEXT: ends [Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}}
// CHECK-NEXT: goto -> B3
} // namespace D6

// D7: `dynamic_cast` to a reference reads the object / to a pointer /
// `typeid`.
namespace D7 {
struct S { virtual ~S(); };
struct T : S { int t; };
void f1(S &r) { use(dynamic_cast<T &>(r).t); }
// CHECK-LABEL: root D7::f1 function
// CHECK:  B0 entry
// CHECK-NEXT: param ParamReferent(r) r  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load ParamReferent(r)  ;{{.*}}
// CHECK-NEXT: %2 = ptr derived T [&ParamReferent(r)] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B4
// CHECK:  B2
// CHECK-NEXT: %3 = deref %2  ;{{.*}}
// CHECK-NEXT: %4 = field %3 t  ;{{.*}}
// CHECK-NEXT: %5 = load %4  ;{{.*}}
// CHECK-NEXT: call direct use [%5] throws  ;{{.*}}
// CHECK-NEXT: goto -> B3 !B4
void f2(S *p) { use(dynamic_cast<T *>(p)->t); }
// CHECK-LABEL: root D7::f2 function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(p) p  ;{{.*}}
// CHECK-NEXT: decl Local(p)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(p)  ;{{.*}}
// CHECK-NEXT: %2 = deref %1  ;{{.*}}
// CHECK-NEXT: %3 = load %2  ;{{.*}}
// CHECK-NEXT: %4 = ptr derived T [%1]  ;{{.*}}
// CHECK-NEXT: %5 = deref %4  ;{{.*}}
// CHECK-NEXT: %6 = field %5 t  ;{{.*}}
// CHECK-NEXT: %7 = load %6  ;{{.*}}
// CHECK-NEXT: call direct use [%7] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B3
void f3(S &r) { usep(&typeid(r)); }
// CHECK-LABEL: root D7::f3 function
// CHECK:  B0 entry
// CHECK-NEXT: param ParamReferent(r) r  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load ParamReferent(r)  ;{{.*}}
// CHECK-NEXT: %2 = ptr bits [&StaticLiteral(CXXTypeidExpr)]  ;{{.*}}
// CHECK-NEXT: call direct usep [%2] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B3
} // namespace D7

// D8: one root of a default member initializer, used in braces twice / in
// parentheses.
namespace D8 {
struct T { int x; int y = D().v; };
void f1() { T t{1}; T v{3}; }
// CHECK-LABEL: root D8::f1 function
// CHECK-NEXT: context 1 default-initializer in 0
// CHECK-NEXT: context 2 default-initializer in 0
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: store init Local(t).Field(x) [num]  ;{{.*}}
// CHECK-NEXT: %1 = default y throws  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B2 !B6
// CHECK:  B2
// CHECK-NEXT: decl Temporary#1(MaterializeTemporaryExpr)  ;{{.*}} ctx 1
// CHECK-NEXT: store init Local(t).Field(y) [%1]  ;{{.*}}
// CHECK-NEXT: decl Local(t)  ;{{.*}}
// CHECK-NEXT: ends [Temporary#1(MaterializeTemporaryExpr) D::~D]  ;{{.*}}
// CHECK-NEXT: store init Local(v).Field(x) [num]  ;{{.*}}
// CHECK-NEXT: %2 = default y throws  ;{{.*}} ctx 2
// CHECK-NEXT: goto -> B3 !B4
// CHECK:  B3
// CHECK-NEXT: decl Temporary#2(MaterializeTemporaryExpr)  ;{{.*}} ctx 2
// CHECK-NEXT: store init Local(v).Field(y) [%2]  ;{{.*}}
// CHECK-NEXT: decl Local(v)  ;{{.*}}
// CHECK-NEXT: ends [Temporary#2(MaterializeTemporaryExpr) D::~D]  ;{{.*}}
// CHECK-NEXT: ends [Local(t), Local(v)]  ;{{.*}}
// CHECK-NEXT: goto -> B5
// CHECK:  B4
// CHECK-NEXT: unwound [Local(t)]  ;{{.*}} ctx 2
// CHECK-NEXT: goto -> B6
// CHECK-LABEL: root D8::T::y default-initializer
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: construct Temporary#1(MaterializeTemporaryExpr) D::D throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B5
// CHECK:  B2
// CHECK-NEXT: decl kept Temporary#1(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: %1 = load Temporary#1(MaterializeTemporaryExpr).Field(v)  ;{{.*}}
// CHECK-NEXT: goto -> B3
// CHECK:  B3
// CHECK-NEXT: store init This.Field(y) [%1]  ;{{.*}}
// CHECK-NEXT: goto -> B4
void f2() { T u(2); }
// CHECK-LABEL: root D8::f2 function
// CHECK-NEXT: context 1 default-initializer in 0
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: store init Local(u).Field(x) [num]  ;{{.*}}
// CHECK-NEXT: %1 = default y throws  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B2 !B4
// CHECK:  B2
// CHECK-NEXT: decl Temporary#1(MaterializeTemporaryExpr)  ;{{.*}} ctx 1
// CHECK-NEXT: store init Local(u).Field(y) [%1]  ;{{.*}}
// CHECK-NEXT: decl Local(u)  ;{{.*}}
// CHECK-NEXT: ends [Temporary#1(MaterializeTemporaryExpr) D::~D]  ;{{.*}}
// CHECK-NEXT: ends [Local(u)]  ;{{.*}}
// CHECK-NEXT: goto -> B3
} // namespace D8

// D10: `delete` of a class with a virtual destructor / `p->~V()`: a virtual
// call of its destructor; of a final class, its destructor in `ends`.
namespace D10 {
struct V { V(); virtual ~V(); };
struct F final { F(); virtual ~F(); };
void f1(V *q) { delete q; }
// CHECK-LABEL: root D10::f1 function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(q) q  ;{{.*}}
// CHECK-NEXT: decl Local(q)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(q)  ;{{.*}}
// CHECK-NEXT: %2 = deref %1  ;{{.*}}
// CHECK-NEXT: call virtual D10::V::~V [%2]  ;{{.*}}
// CHECK-NEXT: %3 = deref %1  ;{{.*}}
// CHECK-NEXT: endlife %3  ;{{.*}}
// CHECK-NEXT: call language operator delete [%1, num]  ;{{.*}}
// CHECK-NEXT: goto -> B2
void f2(V *q) { q->~V(); }
// CHECK-LABEL: root D10::f2 function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(q) q  ;{{.*}}
// CHECK-NEXT: decl Local(q)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(q)  ;{{.*}}
// CHECK-NEXT: %2 = deref %1  ;{{.*}}
// CHECK-NEXT: call virtual D10::V::~V [%2]  ;{{.*}}
// CHECK-NEXT: endlife %2  ;{{.*}}
// CHECK-NEXT: goto -> B2
void f3(F *q) { delete q; }
// CHECK-LABEL: root D10::f3 function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(q) q  ;{{.*}}
// CHECK-NEXT: decl Local(q)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(q)  ;{{.*}}
// CHECK-NEXT: %2 = deref %1  ;{{.*}}
// CHECK-NEXT: ends [%2 D10::F::~F]  ;{{.*}}
// CHECK-NEXT: %3 = deref %1  ;{{.*}}
// CHECK-NEXT: endlife %3  ;{{.*}}
// CHECK-NEXT: call language operator delete [%1, num]  ;{{.*}}
// CHECK-NEXT: goto -> B2
} // namespace D10

// D11: `sizeof` of a variable-length array evaluates it, not its elements /
// `sizeof` of a type of variable length evaluates its size.
namespace D11 {
void f1(int n) { int vla[n]; vla[2] = 1; use(sizeof(vla)); use(sizeof(int[n + 1])); }
// CHECK-LABEL: root D11::f1 function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(n) n  ;{{.*}}
// CHECK-NEXT: decl Local(n)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(n)  ;{{.*}}
// CHECK-NEXT: decl Local(vla)  ;{{.*}}
// CHECK-NEXT: store assign Local(vla).Elem(2) [num]  ;{{.*}}
// CHECK-NEXT: goto -> B2
// CHECK:  B2
// CHECK-NEXT: %2 = compute  ;{{.*}}
// CHECK-NEXT: %3 = compute [%2]  ;{{.*}}
// CHECK-NEXT: call direct use [%3] throws  ;{{.*}}
// CHECK-NEXT: goto -> B3 !B6
// CHECK:  B3
// CHECK-NEXT: %4 = load Local(n)  ;{{.*}}
// CHECK-NEXT: %5 = compute [%4, num]  ;{{.*}}
// CHECK-NEXT: %6 = compute [%5]  ;{{.*}}
// CHECK-NEXT: %7 = compute [%6]  ;{{.*}}
// CHECK-NEXT: call direct use [%7] throws  ;{{.*}}
// CHECK-NEXT: goto -> B4 !B5
// CHECK:  B4
// CHECK-NEXT: ends [Local(vla)]  ;{{.*}}
// CHECK-NEXT: goto -> B7
// CHECK:  B5
// CHECK-NEXT: unwound [Local(vla)]  ;{{.*}}
// CHECK-NEXT: goto -> B8
// CHECK:  B6
// CHECK-NEXT: unwound [Local(vla)]  ;{{.*}}
// CHECK-NEXT: goto -> B8
} // namespace D11

// In a lambda that leaves, `[this] { m }` / `[&self] { self.m }` of an
// explicit object parameter: the closure's member that points to (refers
// to) the object, dereferenced.
namespace Self {
template <class F> void store(F);
struct C {
  int m;
  void f0() { store([this] { use(m); }); }
// CHECK-LABEL: root Self::C::f0 function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: store init Temporary#1(LambdaExpr).Field(this) [&This]  ;{{.*}}
// CHECK-NEXT: mkclosure leaves Temporary#1(LambdaExpr) <anonymous>  ;{{.*}}
// CHECK-NEXT: decl Temporary#1(LambdaExpr)  ;{{.*}}
// CHECK-NEXT: call direct Self::store [obj Temporary#1(LambdaExpr)] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B3
// CHECK:  B2
// CHECK-NEXT: ends [Temporary#1(LambdaExpr)]  ;{{.*}}
// CHECK-NEXT: goto -> B4
// CHECK:  B3
// CHECK-NEXT: unwound [Temporary#1(LambdaExpr)]  ;{{.*}}
// CHECK-NEXT: goto -> B5
// CHECK-LABEL: root Self::C::f0()::(lambda)::operator() lambda
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load This.Field(this)  ;{{.*}}
// CHECK-NEXT: %2 = deref %1  ;{{.*}}
// CHECK-NEXT: %3 = field %2 m  ;{{.*}}
// CHECK-NEXT: %4 = load %3  ;{{.*}}
// CHECK-NEXT: call direct use [%4] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B3
  void f1(this C &self) { store([&self] { use(self.m); }); }
// CHECK-LABEL: root Self::C::f1 function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: store bind Temporary#1(LambdaExpr).Field(self) [&This]  ;{{.*}}
// CHECK-NEXT: mkclosure leaves Temporary#1(LambdaExpr) <anonymous>  ;{{.*}}
// CHECK-NEXT: decl Temporary#1(LambdaExpr)  ;{{.*}}
// CHECK-NEXT: call direct Self::store [obj Temporary#1(LambdaExpr)] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B3
// CHECK:  B2
// CHECK-NEXT: ends [Temporary#1(LambdaExpr)]  ;{{.*}}
// CHECK-NEXT: goto -> B4
// CHECK:  B3
// CHECK-NEXT: unwound [Temporary#1(LambdaExpr)]  ;{{.*}}
// CHECK-NEXT: goto -> B5
// CHECK-LABEL: root Self::C::f1(C &)::(lambda)::operator() lambda
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load This.Field(self)  ;{{.*}}
// CHECK-NEXT: %2 = deref %1  ;{{.*}}
// CHECK-NEXT: %3 = field %2 m  ;{{.*}}
// CHECK-NEXT: %4 = load %3  ;{{.*}}
// CHECK-NEXT: call direct use [%4] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B3
};
} // namespace Self

