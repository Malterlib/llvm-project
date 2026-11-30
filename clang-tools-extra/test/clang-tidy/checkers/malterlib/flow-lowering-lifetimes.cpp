// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: dump}}" %s -- -std=c++2c -I %S/Inputs 2>/dev/null | FileCheck %s --enable-var-scope
// Where objects are made and end, and what runs on an exception: a case for
// each defect of the first review of the lowering (D1 to D22), each named by
// it. The verifier's run (flow-lowering-verify.cpp) checks these mechanically.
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
struct nothrow_t {};
extern const nothrow_t nothrow;
} // namespace std
void *operator new(unsigned long, const std::nothrow_t &) noexcept;
void *operator new(unsigned long, void *p) noexcept;

struct CObject {
  CObject();
  CObject(int);
  CObject(const CObject &);
  ~CObject();
  int m_Value;
};
struct CPlain {
  int *m_pValue;
};
void fg_Throws();
void fg_Use(const void *);
int fg_Read(const CObject &);
CObject fg_Make();
int g_Value;
thread_local int g_ThreadValue;

// D1: an await_resume that can throw has its edge, and the branch after the
// suspension keeps both ways.
struct CThrowingResume {
  bool await_ready() noexcept;
  void await_suspend(std::coroutine_handle<>) noexcept;
  int await_resume();
};
struct CTask {
  struct promise_type {
// CHECK-LABEL: root CTask::promise_type::promise_type function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
    CTask get_return_object();
    std::suspend_always initial_suspend() noexcept;
    std::suspend_always final_suspend() noexcept;
    void unhandled_exception();
    void return_value(CPlain);
    CThrowingResume await_transform(int);
  };
};
CTask fg_D1(bool _bChoose) {
// CHECK-LABEL: root fg_D1 function
// CHECK-NEXT: context 1 coroutine-part in 0
// CHECK-NEXT: context 2 coroutine-part in 0
// CHECK-NEXT: context 3 coroutine-part in 0
// CHECK-NEXT: context 4 coroutine-part in 0
// CHECK-NEXT: context 5 coroutine-part in 0
// CHECK-NEXT: context 6 root in 0
// CHECK-NEXT: context 7 coroutine-part in 0
// CHECK-NEXT: context 8 coroutine-part in 0
// CHECK-NEXT: context 9 coroutine-part in 0
// CHECK-NEXT: context 10 coroutine-part in 0
// CHECK:  B0 entry
// CHECK-NEXT: param Local(_bChoose) _bChoose  ;{{.*}}
// CHECK-NEXT: decl Local(_bChoose)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = call language __builtin_coro_size  ;{{.*}} ctx 1
// CHECK-NEXT: %2 = call language operator new [%1] throws  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B2 !B46
// CHECK:  B2
// CHECK-NEXT: %3 = load Local(_bChoose)  ;{{.*}} ctx 2
// CHECK-NEXT: store init Local(_bChoose') [%3]  ;{{.*}} ctx 2
// CHECK-NEXT: decl frame Local(_bChoose')  ;{{.*}} ctx 2
// CHECK-NEXT: goto -> B3
// CHECK:  B3
// CHECK-NEXT: construct Local(__promise) CTask::promise_type::promise_type  ;{{.*}} ctx 3
// CHECK-NEXT: decl frame Local(__promise)  ;{{.*}} ctx 3
// CHECK-NEXT: goto -> B4
// CHECK:  B4
// CHECK-NEXT: call language CTask::promise_type::get_return_object [Local(__promise)] -> ReturnSlot throws  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B5 !B42
// CHECK:  B5
// CHECK-NEXT: rampret [obj ReturnSlot]  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B6
// CHECK:  B6
// CHECK-NEXT: scopeend Local(_bChoose)  ;{{.*}}
// CHECK-NEXT: goto -> B7
// CHECK:  B7
// CHECK-NEXT: call language CTask::promise_type::initial_suspend [Local(__promise)] -> Temporary#1(MaterializeTemporaryExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: decl Temporary#1(MaterializeTemporaryExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: %4 = call language std::suspend_always::await_ready [Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: branch %4 -> B9 B8
// CHECK:  B8
// CHECK-NEXT: %5 = call language __builtin_coro_frame  ;{{.*}} ctx 5
// CHECK-NEXT: call language std::coroutine_handle<CTask::promise_type>::from_address [%5] -> Temporary#2(CallExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: decl Temporary#2(CallExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: construct Temporary#3(ImplicitCastExpr) std::coroutine_handle<>::coroutine_handle [obj Temporary#2(CallExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: decl Temporary#3(ImplicitCastExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: call language std::suspend_always::await_suspend [Temporary#1(MaterializeTemporaryExpr), obj Temporary#3(ImplicitCastExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: suspend initial  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B9 ~B37
// CHECK:  B9
// CHECK-NEXT: call language std::suspend_always::await_resume [Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: expire maybe Temporary#3(ImplicitCastExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: expire maybe Temporary#2(CallExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: expire Temporary#1(MaterializeTemporaryExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B10
// CHECK:  B10
// CHECK-NEXT: store init Local(Value) [num]  ;{{.*}} ctx 6
// CHECK-NEXT: decl Local(Value)  ;{{.*}} ctx 6
// CHECK-NEXT: call language CTask::promise_type::await_transform [Local(__promise), num] -> Temporary#4(MaterializeTemporaryExpr) throws  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B11 !B22
// CHECK:  B11
// CHECK-NEXT: decl Temporary#4(MaterializeTemporaryExpr)  ;{{.*}} ctx 6
// CHECK-NEXT: %6 = call language CThrowingResume::await_ready [Temporary#4(MaterializeTemporaryExpr)]  ;{{.*}} ctx 6
// CHECK-NEXT: branch %6 -> B13 B12
// CHECK:  B12
// CHECK-NEXT: %7 = call language __builtin_coro_frame  ;{{.*}} ctx 6
// CHECK-NEXT: call language std::coroutine_handle<CTask::promise_type>::from_address [%7] -> Temporary#5(CallExpr)  ;{{.*}} ctx 6
// CHECK-NEXT: decl Temporary#5(CallExpr)  ;{{.*}} ctx 6
// CHECK-NEXT: construct Temporary#6(ImplicitCastExpr) std::coroutine_handle<>::coroutine_handle [obj Temporary#5(CallExpr)]  ;{{.*}} ctx 6
// CHECK-NEXT: decl Temporary#6(ImplicitCastExpr)  ;{{.*}} ctx 6
// CHECK-NEXT: call language CThrowingResume::await_suspend [Temporary#4(MaterializeTemporaryExpr), obj Temporary#6(ImplicitCastExpr)]  ;{{.*}} ctx 6
// CHECK-NEXT: suspend await  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B13 ~B18
// CHECK:  B13
// CHECK-NEXT: %8 = call language CThrowingResume::await_resume [Temporary#4(MaterializeTemporaryExpr)] throws  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B14 !B15
// CHECK:  B14
// CHECK-NEXT: store assign Local(Value) [%8]  ;{{.*}} ctx 6
// CHECK-NEXT: expire maybe Temporary#6(ImplicitCastExpr)  ;{{.*}} ctx 6
// CHECK-NEXT: expire maybe Temporary#5(CallExpr)  ;{{.*}} ctx 6
// CHECK-NEXT: expire Temporary#4(MaterializeTemporaryExpr)  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B24
// CHECK:  B15
// CHECK-NEXT: expire maybe Temporary#6(ImplicitCastExpr)  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B16
// CHECK:  B16
// CHECK-NEXT: expire maybe Temporary#5(CallExpr)  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B17
// CHECK:  B17
// CHECK-NEXT: expire Temporary#4(MaterializeTemporaryExpr)  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B22
// CHECK:  B18
// CHECK-NEXT: expire Temporary#6(ImplicitCastExpr)  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B19
// CHECK:  B19
// CHECK-NEXT: expire Temporary#5(CallExpr)  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B20
// CHECK:  B20
// CHECK-NEXT: expire Temporary#4(MaterializeTemporaryExpr)  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B21
// CHECK:  B21
// CHECK-NEXT: scopeend Local(Value)  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B40
// CHECK:  B22
// CHECK-NEXT: dispatch -> B23
// CHECK:  B23
// CHECK-NEXT: store assign Local(Value) [num]  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B24
// CHECK:  B24
// CHECK-NEXT: %9 = load Local(_bChoose')  ;{{.*}} ctx 6
// CHECK-NEXT: branch %9 -> B25 B26
// CHECK:  B25
// CHECK-NEXT: store assign Local(Value) [num]  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B26
// CHECK:  B26
// CHECK-NEXT: store init Temporary#7(InitListExpr).Field(m_pValue) [&Global(g_Value)]  ;{{.*}} ctx 6
// CHECK-NEXT: decl Temporary#7(InitListExpr)  ;{{.*}} ctx 6
// CHECK-NEXT: call language CTask::promise_type::return_value [Local(__promise), obj Temporary#7(InitListExpr)] throws  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B27 !B28
// CHECK:  B27
// CHECK-NEXT: coret  ;{{.*}} ctx 6
// CHECK-NEXT: expire Temporary#7(InitListExpr)  ;{{.*}} ctx 6
// CHECK-NEXT: scopeend Local(Value)  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B31
// CHECK:  B28
// CHECK-NEXT: expire Temporary#7(InitListExpr)  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B29
// CHECK:  B29
// CHECK-NEXT: scopeend Local(Value)  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B30
// CHECK:  B30
// CHECK-NEXT: call language CTask::promise_type::unhandled_exception [Local(__promise)] throws  ;{{.*}} ctx 7
// CHECK-NEXT: goto -> B31 !B46
// CHECK:  B31
// CHECK-NEXT: call language CTask::promise_type::final_suspend [Local(__promise)] -> Temporary#8(MaterializeTemporaryExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: decl Temporary#8(MaterializeTemporaryExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: %10 = call language std::suspend_always::await_ready [Temporary#8(MaterializeTemporaryExpr)]  ;{{.*}} ctx 8
// CHECK-NEXT: branch %10 -> B33 B32
// CHECK:  B32
// CHECK-NEXT: %11 = call language __builtin_coro_frame  ;{{.*}} ctx 8
// CHECK-NEXT: call language std::coroutine_handle<CTask::promise_type>::from_address [%11] -> Temporary#9(CallExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: decl Temporary#9(CallExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: construct Temporary#10(ImplicitCastExpr) std::coroutine_handle<>::coroutine_handle [obj Temporary#9(CallExpr)]  ;{{.*}} ctx 8
// CHECK-NEXT: decl Temporary#10(ImplicitCastExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: call language std::suspend_always::await_suspend [Temporary#8(MaterializeTemporaryExpr), obj Temporary#10(ImplicitCastExpr)]  ;{{.*}} ctx 8
// CHECK-NEXT: suspend final  ;{{.*}} ctx 8
// CHECK-NEXT: goto -> B33 ~B34
// CHECK:  B33
// CHECK-NEXT: call language std::suspend_always::await_resume [Temporary#8(MaterializeTemporaryExpr)]  ;{{.*}} ctx 8
// CHECK-NEXT: expire maybe Temporary#10(ImplicitCastExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: expire maybe Temporary#9(CallExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: expire Temporary#8(MaterializeTemporaryExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: goto -> B40
// CHECK:  B34
// CHECK-NEXT: expire Temporary#10(ImplicitCastExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: goto -> B35
// CHECK:  B35
// CHECK-NEXT: expire Temporary#9(CallExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: goto -> B36
// CHECK:  B36
// CHECK-NEXT: expire Temporary#8(MaterializeTemporaryExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: goto -> B40
// CHECK:  B37
// CHECK-NEXT: expire Temporary#3(ImplicitCastExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B38
// CHECK:  B38
// CHECK-NEXT: expire Temporary#2(CallExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B39
// CHECK:  B39
// CHECK-NEXT: expire Temporary#1(MaterializeTemporaryExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B40
// CHECK:  B40
// CHECK-NEXT: scopeend Local(__promise)  ;{{.*}}
// CHECK-NEXT: scopeend Local(_bChoose')  ;{{.*}}
// CHECK-NEXT: goto -> B41
// CHECK:  B41
// CHECK-NEXT: %12 = call language __builtin_coro_frame  ;{{.*}} ctx 9
// CHECK-NEXT: %13 = call language __builtin_coro_free [%12]  ;{{.*}} ctx 9
// CHECK-NEXT: %14 = call language __builtin_coro_size  ;{{.*}} ctx 9
// CHECK-NEXT: call language operator delete [%13, %14]  ;{{.*}} ctx 9
// CHECK-NEXT: goto -> B45
// CHECK:  B42
// CHECK-NEXT: scopeend Local(_bChoose')  ;{{.*}} ctx 2
// CHECK-NEXT: goto -> B43
// CHECK:  B43
// CHECK-NEXT: scopeend Local(__promise)  ;{{.*}} ctx 3
// CHECK-NEXT: goto -> B44
// CHECK:  B44
// CHECK-NEXT: %15 = call language __builtin_coro_frame  ;{{.*}} ctx 10
// CHECK-NEXT: %16 = call language __builtin_coro_free [%15]  ;{{.*}} ctx 10
// CHECK-NEXT: %17 = call language __builtin_coro_size  ;{{.*}} ctx 10
// CHECK-NEXT: call language operator delete [%16, %17]  ;{{.*}} ctx 10
// CHECK-NEXT: goto -> B46
  int Value = 0;
  try {
    Value = co_await 1;
  } catch (...) {
    Value = 2;
  }
  if (_bChoose)
    Value = 3;
  co_return {&g_Value};
}

// D2: an exception from a lambda called in place, a default argument or a
// default member initializer goes to the `try` around it.
void fg_Default(int = (fg_Throws(), 1));
struct CDefaulted {
  int m_Value = (fg_Throws(), 1);
};
void fg_D2() {
// CHECK-LABEL: root fg_D2 function
// CHECK-NEXT: context 1 inlined-lambda in 0
// CHECK-NEXT: context 2 default-argument in 0
// CHECK-NEXT: context 3 default-initializer in 0
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: mkclosure Temporary#1(MaterializeTemporaryExpr) <anonymous>  ;{{.*}}
// CHECK-NEXT: decl Temporary#1(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: goto -> B2
// CHECK:  B2
// CHECK-NEXT: call direct fg_Throws throws  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B3 !B4
// CHECK:  B3
// CHECK-NEXT: expire Temporary#1(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: goto -> B7
// CHECK:  B4
// CHECK-NEXT: expire Temporary#1(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: goto -> B5
// CHECK:  B5
// CHECK-NEXT: dispatch -> B6
// CHECK:  B6
// CHECK-NEXT: store assign Global(g_Value) [num]  ;{{.*}}
// CHECK-NEXT: goto -> B7
// CHECK:  B7
// CHECK-NEXT: %1 = default  throws  ;{{.*}} ctx 2
// CHECK-NEXT: goto -> B8 !B9
// CHECK:  B8
// CHECK-NEXT: call direct fg_Default [%1] throws  ;{{.*}}
// CHECK-NEXT: goto -> B11 !B9
// CHECK:  B9
// CHECK-NEXT: dispatch -> B10
// CHECK:  B10
// CHECK-NEXT: store assign Global(g_Value) [num]  ;{{.*}}
// CHECK-NEXT: goto -> B11
// CHECK:  B11
// CHECK-NEXT: default m_Value [&Local(Defaulted)] throws  ;{{.*}} ctx 3
// CHECK-NEXT: goto -> B12 !B13
// CHECK:  B12
// CHECK-NEXT: decl Local(Defaulted)  ;{{.*}}
// CHECK-NEXT: scopeend Local(Defaulted)  ;{{.*}}
// CHECK-NEXT: goto -> B15
// CHECK:  B13
// CHECK-NEXT: dispatch -> B14
// CHECK:  B14
// CHECK-NEXT: store assign Global(g_Value) [num]  ;{{.*}}
// CHECK-NEXT: goto -> B15
// CHECK-LABEL: root fg_Default(#param0) default-argument
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: call direct fg_Throws throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B4
// CHECK:  B2
// CHECK-NEXT: ret [num]  ;{{.*}}
// CHECK-NEXT: goto -> B3
// CHECK-LABEL: root CDefaulted::m_Value default-initializer
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: call direct fg_Throws throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B4
// CHECK:  B2
// CHECK-NEXT: store init This.Field(m_Value) [num]  ;{{.*}}
// CHECK-NEXT: goto -> B3
  try {
    [&] { fg_Throws(); }();
  } catch (...) {
    g_Value = 1;
  }
  try {
    fg_Default();
  } catch (...) {
    g_Value = 2;
  }
  try {
    CDefaulted Defaulted{};
  } catch (...) {
    g_Value = 3;
  }
}

// D3: a static local's initializer keeps its branches.
int fg_D3(bool _bChoose, int _Value) {
// CHECK-LABEL: root fg_D3 function
// CHECK-NEXT: context 1 static-initializer in 0
// CHECK-NEXT: context 2 static-initializer in 0
// CHECK:  B0 entry
// CHECK-NEXT: param Local(_bChoose) _bChoose  ;{{.*}}
// CHECK-NEXT: decl Local(_bChoose)  ;{{.*}}
// CHECK-NEXT: param Local(_Value) _Value  ;{{.*}}
// CHECK-NEXT: decl Local(_Value)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: goto -> B2 B2
// CHECK:  B2
// CHECK-NEXT: once Global(s_Value) -> B3 B10
// CHECK:  B3
// CHECK-NEXT: %1 = load Local(_bChoose)  ;{{.*}} ctx 1
// CHECK-NEXT: branch %1 -> B4 B8
// CHECK:  B4
// CHECK-NEXT: construct Temporary#1(MaterializeTemporaryExpr) CObject::CObject throws  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B5 !B22
// CHECK:  B5
// CHECK-NEXT: decl Temporary#1(MaterializeTemporaryExpr)  ;{{.*}} ctx 1
// CHECK-NEXT: %4 = call direct fg_Read [&Temporary#1(MaterializeTemporaryExpr)] throws  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B6 !B7
// CHECK:  B6
// CHECK-NEXT: %3 = move [%4]  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B9
// CHECK:  B7
// CHECK-NEXT: dtor Temporary#1(MaterializeTemporaryExpr) CObject::~CObject  ;{{.*}} ctx 1
// CHECK-NEXT: expire Temporary#1(MaterializeTemporaryExpr)  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B22
// CHECK:  B8
// CHECK-NEXT: %2 = load Local(_Value)  ;{{.*}} ctx 1
// CHECK-NEXT: %3 = move [%2]  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B9
// CHECK:  B9
// CHECK-NEXT: store init Global(s_Value) [%3]  ;{{.*}}
// CHECK-NEXT: dtor maybe Temporary#1(MaterializeTemporaryExpr) CObject::~CObject  ;{{.*}} ctx 1
// CHECK-NEXT: expire maybe Temporary#1(MaterializeTemporaryExpr)  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B10
// CHECK:  B10
// CHECK-NEXT: goto -> B11 B11
// CHECK:  B11
// CHECK-NEXT: once Global(s_Object) -> B12 B20
// CHECK:  B12
// CHECK-NEXT: %5 = load Local(_Value)  ;{{.*}} ctx 2
// CHECK-NEXT: %6 = compute [%5]  ;{{.*}} ctx 2
// CHECK-NEXT: branch %6 -> B13 B17
// CHECK:  B13
// CHECK-NEXT: construct Temporary#2(MaterializeTemporaryExpr) CObject::CObject throws  ;{{.*}} ctx 2
// CHECK-NEXT: goto -> B14 !B22
// CHECK:  B14
// CHECK-NEXT: decl Temporary#2(MaterializeTemporaryExpr)  ;{{.*}} ctx 2
// CHECK-NEXT: %7 = call direct fg_Read [&Temporary#2(MaterializeTemporaryExpr)] throws  ;{{.*}} ctx 2
// CHECK-NEXT: goto -> B15 !B16
// CHECK:  B15
// CHECK-NEXT: %8 = compute [%7]  ;{{.*}} ctx 2
// CHECK-NEXT: goto -> B17
// CHECK:  B16
// CHECK-NEXT: dtor Temporary#2(MaterializeTemporaryExpr) CObject::~CObject  ;{{.*}} ctx 2
// CHECK-NEXT: expire Temporary#2(MaterializeTemporaryExpr)  ;{{.*}} ctx 2
// CHECK-NEXT: goto -> B22
// CHECK:  B17
// CHECK-NEXT: %9 = compute [%6, %8]  ;{{.*}} ctx 2
// CHECK-NEXT: %10 = compute [%9]  ;{{.*}} ctx 2
// CHECK-NEXT: construct Global(s_Object) CObject::CObject [%10] throws  ;{{.*}} ctx 2
// CHECK-NEXT: goto -> B18 !B19
// CHECK:  B18
// CHECK-NEXT: dtor maybe Temporary#2(MaterializeTemporaryExpr) CObject::~CObject  ;{{.*}} ctx 2
// CHECK-NEXT: expire maybe Temporary#2(MaterializeTemporaryExpr)  ;{{.*}} ctx 2
// CHECK-NEXT: goto -> B20
// CHECK:  B19
// CHECK-NEXT: dtor maybe Temporary#2(MaterializeTemporaryExpr) CObject::~CObject  ;{{.*}} ctx 2
// CHECK-NEXT: expire maybe Temporary#2(MaterializeTemporaryExpr)  ;{{.*}} ctx 2
// CHECK-NEXT: goto -> B22
// CHECK:  B20
// CHECK-NEXT: %11 = load Global(s_Value)  ;{{.*}}
// CHECK-NEXT: %12 = load Global(s_Object).Field(m_Value)  ;{{.*}}
// CHECK-NEXT: %13 = compute [%11, %12]  ;{{.*}}
// CHECK-NEXT: ret [%13]  ;{{.*}}
// CHECK-NEXT: goto -> B21
  static int s_Value = _bChoose ? fg_Read(CObject()) : _Value;
  static CObject s_Object(_Value && fg_Read(CObject()));
  return s_Value + s_Object.m_Value;
}

// D4: each use of a default member initializer is its own context with its
// own object.
struct CInitialized {
  int m_First;
  int m_Second = m_First + 1;
  int *m_pFirst = &m_First;
};
void fg_D4() {
// CHECK-LABEL: root fg_D4 function
// CHECK-NEXT: context 1 default-initializer in 0
// CHECK-NEXT: context 2 default-initializer in 0
// CHECK-NEXT: context 3 default-initializer in 0
// CHECK-NEXT: context 4 default-initializer in 0
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: store init Local(First).Field(m_First) [num]  ;{{.*}}
// CHECK-NEXT: default m_Second [&Local(First)]  ;{{.*}} ctx 1
// CHECK-NEXT: default m_pFirst [&Local(First)]  ;{{.*}} ctx 2
// CHECK-NEXT: decl Local(First)  ;{{.*}}
// CHECK-NEXT: store init Local(Second).Field(m_First) [num]  ;{{.*}}
// CHECK-NEXT: default m_Second [&Local(Second)]  ;{{.*}} ctx 3
// CHECK-NEXT: default m_pFirst [&Local(Second)]  ;{{.*}} ctx 4
// CHECK-NEXT: decl Local(Second)  ;{{.*}}
// CHECK-NEXT: %1 = ptr bits [&Local(First)]  ;{{.*}}
// CHECK-NEXT: %2 = ptr const [%1]  ;{{.*}}
// CHECK-NEXT: call direct fg_Use [%2] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B4
// CHECK:  B2
// CHECK-NEXT: %3 = ptr bits [&Local(Second)]  ;{{.*}}
// CHECK-NEXT: %4 = ptr const [%3]  ;{{.*}}
// CHECK-NEXT: call direct fg_Use [%4] throws  ;{{.*}}
// CHECK-NEXT: goto -> B3 !B4
// CHECK:  B3
// CHECK-NEXT: scopeend Local(Second)  ;{{.*}}
// CHECK-NEXT: scopeend Local(First)  ;{{.*}}
// CHECK-NEXT: goto -> B6
// CHECK:  B4
// CHECK-NEXT: scopeend Local(Second)  ;{{.*}}
// CHECK-NEXT: goto -> B5
// CHECK:  B5
// CHECK-NEXT: scopeend Local(First)  ;{{.*}}
// CHECK-NEXT: goto -> B7
// CHECK-LABEL: root CInitialized::m_Second default-initializer
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load This.Field(m_First)  ;{{.*}}
// CHECK-NEXT: %2 = compute [%1, num]  ;{{.*}}
// CHECK-NEXT: goto -> B2
// CHECK:  B2
// CHECK-NEXT: store init This.Field(m_Second) [%2]  ;{{.*}}
// CHECK-NEXT: goto -> B3
// CHECK-LABEL: root CInitialized::m_pFirst default-initializer
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: store init This.Field(m_pFirst) [&This.Field(m_First)]  ;{{.*}}
// CHECK-NEXT: goto -> B2
  CInitialized First{1};
  CInitialized Second{2};
  fg_Use(&First);
  fg_Use(&Second);
}

// D5: a temporary of one arm of a conditional is destroyed if it was made.
int fg_D5(bool _bChoose) {
// CHECK-LABEL: root fg_D5 function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(_bChoose) _bChoose  ;{{.*}}
// CHECK-NEXT: decl Local(_bChoose)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(_bChoose)  ;{{.*}}
// CHECK-NEXT: branch %1 -> B2 B4
// CHECK:  B2
// CHECK-NEXT: construct Temporary#1(MaterializeTemporaryExpr) CObject::CObject throws  ;{{.*}}
// CHECK-NEXT: goto -> B3 !B13
// CHECK:  B3
// CHECK-NEXT: decl Temporary#1(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: %3 = load Temporary#1(MaterializeTemporaryExpr).Field(m_Value)  ;{{.*}}
// CHECK-NEXT: %2 = move [%3]  ;{{.*}}
// CHECK-NEXT: goto -> B5
// CHECK:  B4
// CHECK-NEXT: %2 = move [num]  ;{{.*}}
// CHECK-NEXT: goto -> B5
// CHECK:  B5
// CHECK-NEXT: store init Local(Value) [%2]  ;{{.*}}
// CHECK-NEXT: decl Local(Value)  ;{{.*}}
// CHECK-NEXT: dtor maybe Temporary#1(MaterializeTemporaryExpr) CObject::~CObject  ;{{.*}}
// CHECK-NEXT: expire maybe Temporary#1(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: %4 = load Local(_bChoose)  ;{{.*}}
// CHECK-NEXT: branch %4 -> B6 B10
// CHECK:  B6
// CHECK-NEXT: construct Temporary#2(MaterializeTemporaryExpr) CObject::CObject throws  ;{{.*}}
// CHECK-NEXT: goto -> B7 !B9
// CHECK:  B7
// CHECK-NEXT: decl Temporary#2(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: %5 = load Temporary#2(MaterializeTemporaryExpr).Field(m_Value)  ;{{.*}}
// CHECK-NEXT: %6 = compute [%5]  ;{{.*}}
// CHECK-NEXT: branch %6 -> B8 B10
// CHECK:  B8
// CHECK-NEXT: %7 = move [num]  ;{{.*}}
// CHECK-NEXT: goto -> B11
// CHECK:  B9
// CHECK-NEXT: scopeend Local(Value)  ;{{.*}}
// CHECK-NEXT: goto -> B13
// CHECK:  B10
// CHECK-NEXT: %7 = move [num]  ;{{.*}}
// CHECK-NEXT: goto -> B11
// CHECK:  B11
// CHECK-NEXT: store init Local(Other) [%7]  ;{{.*}}
// CHECK-NEXT: decl Local(Other)  ;{{.*}}
// CHECK-NEXT: dtor maybe Temporary#2(MaterializeTemporaryExpr) CObject::~CObject  ;{{.*}}
// CHECK-NEXT: expire maybe Temporary#2(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: %8 = load Local(Value)  ;{{.*}}
// CHECK-NEXT: %9 = load Local(Other)  ;{{.*}}
// CHECK-NEXT: %10 = compute [%8, %9]  ;{{.*}}
// CHECK-NEXT: ret [%10]  ;{{.*}}
// CHECK-NEXT: scopeend Local(Other)  ;{{.*}}
// CHECK-NEXT: scopeend Local(Value)  ;{{.*}}
// CHECK-NEXT: goto -> B12
  int Value = _bChoose ? CObject().m_Value : 0;
  int Other = (_bChoose && CObject().m_Value) ? 1 : 2;
  return Value + Other;
}

// D6: the argument of `co_return` initializes return_value's parameter.
CTask fg_D6(bool _bChoose) {
// CHECK-LABEL: root fg_D6 function
// CHECK-NEXT: context 1 coroutine-part in 0
// CHECK-NEXT: context 2 coroutine-part in 0
// CHECK-NEXT: context 3 coroutine-part in 0
// CHECK-NEXT: context 4 coroutine-part in 0
// CHECK-NEXT: context 5 coroutine-part in 0
// CHECK-NEXT: context 6 root in 0
// CHECK-NEXT: context 7 coroutine-part in 0
// CHECK-NEXT: context 8 coroutine-part in 0
// CHECK-NEXT: context 9 coroutine-part in 0
// CHECK-NEXT: context 10 coroutine-part in 0
// CHECK:  B0 entry
// CHECK-NEXT: param Local(_bChoose) _bChoose  ;{{.*}}
// CHECK-NEXT: decl Local(_bChoose)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = call language __builtin_coro_size  ;{{.*}} ctx 1
// CHECK-NEXT: %2 = call language operator new [%1] throws  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B2 !B33
// CHECK:  B2
// CHECK-NEXT: %3 = load Local(_bChoose)  ;{{.*}} ctx 2
// CHECK-NEXT: store init Local(_bChoose') [%3]  ;{{.*}} ctx 2
// CHECK-NEXT: decl frame Local(_bChoose')  ;{{.*}} ctx 2
// CHECK-NEXT: goto -> B3
// CHECK:  B3
// CHECK-NEXT: construct Local(__promise) CTask::promise_type::promise_type  ;{{.*}} ctx 3
// CHECK-NEXT: decl frame Local(__promise)  ;{{.*}} ctx 3
// CHECK-NEXT: goto -> B4
// CHECK:  B4
// CHECK-NEXT: call language CTask::promise_type::get_return_object [Local(__promise)] -> ReturnSlot throws  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B5 !B29
// CHECK:  B5
// CHECK-NEXT: rampret [obj ReturnSlot]  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B6
// CHECK:  B6
// CHECK-NEXT: scopeend Local(_bChoose)  ;{{.*}}
// CHECK-NEXT: goto -> B7
// CHECK:  B7
// CHECK-NEXT: call language CTask::promise_type::initial_suspend [Local(__promise)] -> Temporary#1(MaterializeTemporaryExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: decl Temporary#1(MaterializeTemporaryExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: %4 = call language std::suspend_always::await_ready [Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: branch %4 -> B9 B8
// CHECK:  B8
// CHECK-NEXT: %5 = call language __builtin_coro_frame  ;{{.*}} ctx 5
// CHECK-NEXT: call language std::coroutine_handle<CTask::promise_type>::from_address [%5] -> Temporary#2(CallExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: decl Temporary#2(CallExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: construct Temporary#3(ImplicitCastExpr) std::coroutine_handle<>::coroutine_handle [obj Temporary#2(CallExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: decl Temporary#3(ImplicitCastExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: call language std::suspend_always::await_suspend [Temporary#1(MaterializeTemporaryExpr), obj Temporary#3(ImplicitCastExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: suspend initial  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B9 ~B24
// CHECK:  B9
// CHECK-NEXT: call language std::suspend_always::await_resume [Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: expire maybe Temporary#3(ImplicitCastExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: expire maybe Temporary#2(CallExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: expire Temporary#1(MaterializeTemporaryExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B10
// CHECK:  B10
// CHECK-NEXT: %6 = load Local(_bChoose')  ;{{.*}} ctx 6
// CHECK-NEXT: branch %6 -> B11 B14
// CHECK:  B11
// CHECK-NEXT: store init Temporary#5(InitListExpr).Field(m_pValue) [&ThreadLocal(g_ThreadValue)]  ;{{.*}} ctx 6
// CHECK-NEXT: decl Temporary#5(InitListExpr)  ;{{.*}} ctx 6
// CHECK-NEXT: call language CTask::promise_type::return_value [Local(__promise), obj Temporary#5(InitListExpr)] throws  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B12 !B13
// CHECK:  B12
// CHECK-NEXT: coret  ;{{.*}} ctx 6
// CHECK-NEXT: expire Temporary#5(InitListExpr)  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B18
// CHECK:  B13
// CHECK-NEXT: expire Temporary#5(InitListExpr)  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B17
// CHECK:  B14
// CHECK-NEXT: store init Temporary#4(CXXFunctionalCastExpr).Field(m_pValue) [&ThreadLocal(g_ThreadValue)]  ;{{.*}} ctx 6
// CHECK-NEXT: decl Temporary#4(CXXFunctionalCastExpr)  ;{{.*}} ctx 6
// CHECK-NEXT: call language CTask::promise_type::return_value [Local(__promise), obj Temporary#4(CXXFunctionalCastExpr)] throws  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B15 !B16
// CHECK:  B15
// CHECK-NEXT: coret  ;{{.*}} ctx 6
// CHECK-NEXT: expire Temporary#4(CXXFunctionalCastExpr)  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B18
// CHECK:  B16
// CHECK-NEXT: expire Temporary#4(CXXFunctionalCastExpr)  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B17
// CHECK:  B17
// CHECK-NEXT: call language CTask::promise_type::unhandled_exception [Local(__promise)] throws  ;{{.*}} ctx 7
// CHECK-NEXT: goto -> B18 !B33
// CHECK:  B18
// CHECK-NEXT: call language CTask::promise_type::final_suspend [Local(__promise)] -> Temporary#6(MaterializeTemporaryExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: decl Temporary#6(MaterializeTemporaryExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: %7 = call language std::suspend_always::await_ready [Temporary#6(MaterializeTemporaryExpr)]  ;{{.*}} ctx 8
// CHECK-NEXT: branch %7 -> B20 B19
// CHECK:  B19
// CHECK-NEXT: %8 = call language __builtin_coro_frame  ;{{.*}} ctx 8
// CHECK-NEXT: call language std::coroutine_handle<CTask::promise_type>::from_address [%8] -> Temporary#7(CallExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: decl Temporary#7(CallExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: construct Temporary#8(ImplicitCastExpr) std::coroutine_handle<>::coroutine_handle [obj Temporary#7(CallExpr)]  ;{{.*}} ctx 8
// CHECK-NEXT: decl Temporary#8(ImplicitCastExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: call language std::suspend_always::await_suspend [Temporary#6(MaterializeTemporaryExpr), obj Temporary#8(ImplicitCastExpr)]  ;{{.*}} ctx 8
// CHECK-NEXT: suspend final  ;{{.*}} ctx 8
// CHECK-NEXT: goto -> B20 ~B21
// CHECK:  B20
// CHECK-NEXT: call language std::suspend_always::await_resume [Temporary#6(MaterializeTemporaryExpr)]  ;{{.*}} ctx 8
// CHECK-NEXT: expire maybe Temporary#8(ImplicitCastExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: expire maybe Temporary#7(CallExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: expire Temporary#6(MaterializeTemporaryExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: goto -> B27
// CHECK:  B21
// CHECK-NEXT: expire Temporary#8(ImplicitCastExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: goto -> B22
// CHECK:  B22
// CHECK-NEXT: expire Temporary#7(CallExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: goto -> B23
// CHECK:  B23
// CHECK-NEXT: expire Temporary#6(MaterializeTemporaryExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: goto -> B27
// CHECK:  B24
// CHECK-NEXT: expire Temporary#3(ImplicitCastExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B25
// CHECK:  B25
// CHECK-NEXT: expire Temporary#2(CallExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B26
// CHECK:  B26
// CHECK-NEXT: expire Temporary#1(MaterializeTemporaryExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B27
// CHECK:  B27
// CHECK-NEXT: scopeend Local(__promise)  ;{{.*}}
// CHECK-NEXT: scopeend Local(_bChoose')  ;{{.*}}
// CHECK-NEXT: goto -> B28
// CHECK:  B28
// CHECK-NEXT: %9 = call language __builtin_coro_frame  ;{{.*}} ctx 9
// CHECK-NEXT: %10 = call language __builtin_coro_free [%9]  ;{{.*}} ctx 9
// CHECK-NEXT: %11 = call language __builtin_coro_size  ;{{.*}} ctx 9
// CHECK-NEXT: call language operator delete [%10, %11]  ;{{.*}} ctx 9
// CHECK-NEXT: goto -> B32
// CHECK:  B29
// CHECK-NEXT: scopeend Local(_bChoose')  ;{{.*}} ctx 2
// CHECK-NEXT: goto -> B30
// CHECK:  B30
// CHECK-NEXT: scopeend Local(__promise)  ;{{.*}} ctx 3
// CHECK-NEXT: goto -> B31
// CHECK:  B31
// CHECK-NEXT: %12 = call language __builtin_coro_frame  ;{{.*}} ctx 10
// CHECK-NEXT: %13 = call language __builtin_coro_free [%12]  ;{{.*}} ctx 10
// CHECK-NEXT: %14 = call language __builtin_coro_size  ;{{.*}} ctx 10
// CHECK-NEXT: call language operator delete [%13, %14]  ;{{.*}} ctx 10
// CHECK-NEXT: goto -> B33
  if (_bChoose)
    co_return {&g_ThreadValue};
  co_return CPlain{&g_ThreadValue};
}

// D7: a constructor's or destructor's function-try-block: the members are
// destroyed before the handler, whose end rethrows.
struct CFunctionTry {
  CObject m_Object;
  CFunctionTry() try : m_Object() { fg_Throws(); } catch (...) { g_Value = 1; }
// CHECK-LABEL: root CFunctionTry::CFunctionTry function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: construct This.Field(m_Object) CObject::CObject throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B4
// CHECK:  B2
// CHECK-NEXT: initdone This.Field(m_Object)  ;{{.*}}
// CHECK-NEXT: call direct fg_Throws throws  ;{{.*}}
// CHECK-NEXT: goto -> B7 !B3
// CHECK:  B3
// CHECK-NEXT: dtor This.Field(m_Object) CObject::~CObject  ;{{.*}}
// CHECK-NEXT: goto -> B4
// CHECK:  B4
// CHECK-NEXT: dispatch -> B5
// CHECK:  B5
// CHECK-NEXT: store assign Global(g_Value) [num]  ;{{.*}}
// CHECK-NEXT: goto -> B6
// CHECK:  B6
// CHECK-NEXT: throw throws  ;{{.*}}
// CHECK-NEXT: goto -> !B8
  ~CFunctionTry() try { fg_Throws(); } catch (...) { g_Value = 2; }
// CHECK-LABEL: root CFunctionTry::~CFunctionTry function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: call direct fg_Throws throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B3
// CHECK:  B2
// CHECK-NEXT: dtor This.Field(m_Object) CObject::~CObject  ;{{.*}}
// CHECK-NEXT: goto -> B7
// CHECK:  B3
// CHECK-NEXT: dtor This.Field(m_Object) CObject::~CObject  ;{{.*}}
// CHECK-NEXT: goto -> B4
// CHECK:  B4
// CHECK-NEXT: dispatch -> B5
// CHECK:  B5
// CHECK-NEXT: store assign Global(g_Value) [num]  ;{{.*}}
// CHECK-NEXT: goto -> B6
// CHECK:  B6
// CHECK-NEXT: throw throws  ;{{.*}}
// CHECK-NEXT: goto -> !B8
};

// D8: `this` in a lambda that leaves is the object it captured, also in a
// lambda called in place in it and in a default member initializer there.
struct CSelf {
  void *m_pSelf = this;
};
struct CThis {
  int m_Value;
  void f_D8() {
// CHECK-LABEL: root CThis::f_D8 function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: store init Local(fLeaves).Field(this) [&This]  ;{{.*}}
// CHECK-NEXT: mkclosure leaves Local(fLeaves) <anonymous>  ;{{.*}}
// CHECK-NEXT: decl Local(fLeaves)  ;{{.*}}
// CHECK-NEXT: %1 = ptr bits [&Local(fLeaves)]  ;{{.*}}
// CHECK-NEXT: %2 = ptr const [%1]  ;{{.*}}
// CHECK-NEXT: call direct fg_Use [%2] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B3
// CHECK:  B2
// CHECK-NEXT: scopeend Local(fLeaves)  ;{{.*}}
// CHECK-NEXT: goto -> B4
// CHECK:  B3
// CHECK-NEXT: scopeend Local(fLeaves)  ;{{.*}}
// CHECK-NEXT: goto -> B5
    auto fLeaves = [this] {
// CHECK-LABEL: root CThis::f_D8()::(lambda)::operator() lambda
// CHECK-NEXT: context 1 default-initializer in 0
// CHECK-NEXT: context 2 inlined-lambda in 0
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: default m_pSelf [&Local(Self)]  ;{{.*}} ctx 1
// CHECK-NEXT: decl Local(Self)  ;{{.*}}
// CHECK-NEXT: %1 = load This.Field(this)  ;{{.*}}
// CHECK-NEXT: store init Temporary#1(MaterializeTemporaryExpr).Field(this) [%1]  ;{{.*}}
// CHECK-NEXT: mkclosure Temporary#1(MaterializeTemporaryExpr) <anonymous>  ;{{.*}}
// CHECK-NEXT: decl Temporary#1(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: goto -> B2
// CHECK:  B2
// CHECK-NEXT: %2 = load This.Field(this)  ;{{.*}} ctx 2
// CHECK-NEXT: %3 = ptr bits [%2]  ;{{.*}} ctx 2
// CHECK-NEXT: %4 = ptr const [%3]  ;{{.*}} ctx 2
// CHECK-NEXT: call direct fg_Use [%4] throws  ;{{.*}} ctx 2
// CHECK-NEXT: goto -> B3 !B6
// CHECK:  B3
// CHECK-NEXT: %5 = load This.Field(this)  ;{{.*}} ctx 2
// CHECK-NEXT: %6 = deref %5  ;{{.*}} ctx 2
// CHECK-NEXT: %7 = field %6 m_Value  ;{{.*}} ctx 2
// CHECK-NEXT: store assign %7 [num]  ;{{.*}} ctx 2
// CHECK-NEXT: goto -> B4
// CHECK:  B4
// CHECK-NEXT: expire Temporary#1(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: %8 = ptr bits [&Local(Self)]  ;{{.*}}
// CHECK-NEXT: %9 = ptr const [%8]  ;{{.*}}
// CHECK-NEXT: call direct fg_Use [%9] throws  ;{{.*}}
// CHECK-NEXT: goto -> B5 !B7
// CHECK:  B5
// CHECK-NEXT: scopeend Local(Self)  ;{{.*}}
// CHECK-NEXT: goto -> B8
// CHECK:  B6
// CHECK-NEXT: expire Temporary#1(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: goto -> B7
// CHECK:  B7
// CHECK-NEXT: scopeend Local(Self)  ;{{.*}}
// CHECK-NEXT: goto -> B9
// CHECK-LABEL: root CSelf::m_pSelf default-initializer
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = ptr bits [&This]  ;{{.*}}
// CHECK-NEXT: goto -> B2
// CHECK:  B2
// CHECK-NEXT: store init This.Field(m_pSelf) [%1]  ;{{.*}}
// CHECK-NEXT: goto -> B3
      CSelf Self{};
      [&] { fg_Use(this); m_Value = 2; }();
      fg_Use(&Self);
    };
    fg_Use(&fLeaves);
  }
};

// D9: an init-capture by reference of a lambda called in place is a member
// of the closure, which refers to what initialized it.
int fg_D9(int &_Value) {
// CHECK-LABEL: root fg_D9 function
// CHECK-NEXT: context 1 inlined-lambda in 0
// CHECK:  B0 entry
// CHECK-NEXT: param ParamReferent(_Value) _Value  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: store bind Temporary#1(MaterializeTemporaryExpr).Field(Captured) [&ParamReferent(_Value)]  ;{{.*}}
// CHECK-NEXT: mkclosure Temporary#1(MaterializeTemporaryExpr) <anonymous>  ;{{.*}}
// CHECK-NEXT: decl Temporary#1(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: goto -> B2
// CHECK:  B2
// CHECK-NEXT: %2 = load Temporary#1(MaterializeTemporaryExpr).Field(Captured)  ;{{.*}} ctx 1
// CHECK-NEXT: %3 = deref %2  ;{{.*}} ctx 1
// CHECK-NEXT: %4 = load %3  ;{{.*}} ctx 1
// CHECK-NEXT: %1 = move [%4]  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B3
// CHECK:  B3
// CHECK-NEXT: ret [%1]  ;{{.*}}
// CHECK-NEXT: expire Temporary#1(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: goto -> B4
  return [&Captured = _Value] { return Captured; }();
}

// D10: a by-value explicit object parameter is the argument once.
struct CExplicit {
  int m_Value;
  int f_ByValue(this CExplicit _Self, int _Add) { return _Self.m_Value + _Add; }
// CHECK-LABEL: root CExplicit::f_ByValue function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(_Self) _Self  ;{{.*}}
// CHECK-NEXT: decl Local(_Self)  ;{{.*}}
// CHECK-NEXT: param Local(_Add) _Add  ;{{.*}}
// CHECK-NEXT: decl Local(_Add)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(_Self).Field(m_Value)  ;{{.*}}
// CHECK-NEXT: %2 = load Local(_Add)  ;{{.*}}
// CHECK-NEXT: %3 = compute [%1, %2]  ;{{.*}}
// CHECK-NEXT: ret [%3]  ;{{.*}}
// CHECK-NEXT: goto -> B2
  int f_ByReference(this CExplicit &_Self, int _Add) { return _Self.m_Value + _Add; }
// CHECK-LABEL: root CExplicit::f_ByReference function
// CHECK:  B0 entry
// CHECK-NEXT: param ParamReferent(_Self) _Self  ;{{.*}}
// CHECK-NEXT: param Local(_Add) _Add  ;{{.*}}
// CHECK-NEXT: decl Local(_Add)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load ParamReferent(_Self).Field(m_Value)  ;{{.*}}
// CHECK-NEXT: %2 = load Local(_Add)  ;{{.*}}
// CHECK-NEXT: %3 = compute [%1, %2]  ;{{.*}}
// CHECK-NEXT: ret [%3]  ;{{.*}}
// CHECK-NEXT: goto -> B2
// CHECK-LABEL: root CExplicit::CExplicit function
// CHECK:  B0 entry
// CHECK-NEXT: param ParamReferent(#param0)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load ParamReferent(#param0).Field(m_Value)  ;{{.*}}
// CHECK-NEXT: store init This.Field(m_Value) [%1]  ;{{.*}}
// CHECK-NEXT: initdone This.Field(m_Value)  ;{{.*}}
// CHECK-NEXT: goto -> B2
};
int fg_D10(CExplicit &_Object) {
// CHECK-LABEL: root fg_D10 function
// CHECK:  B0 entry
// CHECK-NEXT: param ParamReferent(_Object) _Object  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: construct Temporary#1(CXXConstructExpr) CExplicit::CExplicit [&ParamReferent(_Object)]  ;{{.*}}
// CHECK-NEXT: decl Temporary#1(CXXConstructExpr)  ;{{.*}}
// CHECK-NEXT: %1 = call direct CExplicit::f_ByValue [obj Temporary#1(CXXConstructExpr), num] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B4
// CHECK:  B2
// CHECK-NEXT: %2 = call direct CExplicit::f_ByReference [ParamReferent(_Object), num] throws  ;{{.*}}
// CHECK-NEXT: goto -> B3 !B4
// CHECK:  B3
// CHECK-NEXT: %3 = compute [%1, %2]  ;{{.*}}
// CHECK-NEXT: ret [%3]  ;{{.*}}
// CHECK-NEXT: expire Temporary#1(CXXConstructExpr)  ;{{.*}}
// CHECK-NEXT: goto -> B5
// CHECK:  B4
// CHECK-NEXT: expire Temporary#1(CXXConstructExpr)  ;{{.*}}
// CHECK-NEXT: goto -> B6
  return _Object.f_ByValue(1) + _Object.f_ByReference(2);
}

// D11: an inheriting constructor passes the values of by-value parameters
// and the places of reference ones.
struct CInheritedBase {
  CInheritedBase(int *_pValue, int _Value, int &_Reference);
};
struct CInheriting : CInheritedBase {
  using CInheritedBase::CInheritedBase;
// CHECK-LABEL: root CInheriting::CInheritedBase function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(#param0)  ;{{.*}}
// CHECK-NEXT: decl Local(#param0)  ;{{.*}}
// CHECK-NEXT: param Local(#param1)  ;{{.*}}
// CHECK-NEXT: decl Local(#param1)  ;{{.*}}
// CHECK-NEXT: param ParamReferent(#param2)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(#param0)  ;{{.*}}
// CHECK-NEXT: %2 = load Local(#param1)  ;{{.*}}
// CHECK-NEXT: construct inherited This.Base(CInheritedBase) CInheritedBase::CInheritedBase [%1, %2, &ParamReferent(#param2)] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B4
// CHECK:  B2
// CHECK-NEXT: initdone This.Base(CInheritedBase)  ;{{.*}}
// CHECK-NEXT: goto -> B3
};
void fg_D11(int *_pValue, int &_Reference) {
// CHECK-LABEL: root fg_D11 function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(_pValue) _pValue  ;{{.*}}
// CHECK-NEXT: decl Local(_pValue)  ;{{.*}}
// CHECK-NEXT: param ParamReferent(_Reference) _Reference  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(_pValue)  ;{{.*}}
// CHECK-NEXT: construct Local(Inheriting) CInheriting::CInheritedBase [%1, num, &ParamReferent(_Reference)] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B4
// CHECK:  B2
// CHECK-NEXT: decl Local(Inheriting)  ;{{.*}}
// CHECK-NEXT: scopeend Local(Inheriting)  ;{{.*}}
// CHECK-NEXT: goto -> B3
  CInheriting Inheriting(_pValue, 1, _Reference);
}

// D12: an extended temporary is destroyed by its own type where the
// reference ends: through a member, an aggregate's reference member, the
// initializer of a range-based `for`.
struct CHolder {
// CHECK-LABEL: root CHolder::~CHolder function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: dtor This.Field(m_Object) CObject::~CObject  ;{{.*}}
// CHECK-NEXT: goto -> B2
  CObject m_Object;
  int m_Value;
  CObject *begin();
  CObject *end();
};
CHolder fg_MakeHolder();
struct CReferring {
  const CObject &m_Object;
};
int fg_D12() {
// CHECK-LABEL: root fg_D12 function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: call direct fg_MakeHolder -> Temporary#1(MaterializeTemporaryExpr) throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B25
// CHECK:  B2
// CHECK-NEXT: decl Temporary#1(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: store bind Local(Object) [&Temporary#1(MaterializeTemporaryExpr).Field(m_Object)]  ;{{.*}}
// CHECK-NEXT: decl Local(Object)  ;{{.*}}
// CHECK-NEXT: call direct fg_MakeHolder -> Temporary#2(MaterializeTemporaryExpr) throws  ;{{.*}}
// CHECK-NEXT: goto -> B3 !B22
// CHECK:  B3
// CHECK-NEXT: decl Temporary#2(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: store bind Local(Value) [&Temporary#2(MaterializeTemporaryExpr).Field(m_Value)]  ;{{.*}}
// CHECK-NEXT: decl Local(Value)  ;{{.*}}
// CHECK-NEXT: construct Temporary#3(MaterializeTemporaryExpr) CObject::CObject throws  ;{{.*}}
// CHECK-NEXT: goto -> B4 !B20
// CHECK:  B4
// CHECK-NEXT: decl Temporary#3(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: store bind Local(Referring).Field(m_Object) [&Temporary#3(MaterializeTemporaryExpr)]  ;{{.*}}
// CHECK-NEXT: decl Local(Referring)  ;{{.*}}
// CHECK-NEXT: %1 = load Local(Object)  ;{{.*}}
// CHECK-NEXT: %2 = deref %1  ;{{.*}}
// CHECK-NEXT: %3 = field %2 m_Value  ;{{.*}}
// CHECK-NEXT: %4 = load %3  ;{{.*}}
// CHECK-NEXT: %5 = load Local(Value)  ;{{.*}}
// CHECK-NEXT: %6 = deref %5  ;{{.*}}
// CHECK-NEXT: %7 = load %6  ;{{.*}}
// CHECK-NEXT: %8 = compute [%4, %7]  ;{{.*}}
// CHECK-NEXT: %9 = load Local(Referring).Field(m_Object)  ;{{.*}}
// CHECK-NEXT: %10 = deref %9  ;{{.*}}
// CHECK-NEXT: %11 = field %10 m_Value  ;{{.*}}
// CHECK-NEXT: %12 = load %11  ;{{.*}}
// CHECK-NEXT: %13 = compute [%8, %12]  ;{{.*}}
// CHECK-NEXT: store init Local(Sum) [%13]  ;{{.*}}
// CHECK-NEXT: decl Local(Sum)  ;{{.*}}
// CHECK-NEXT: call direct fg_MakeHolder -> Temporary#4(MaterializeTemporaryExpr) throws  ;{{.*}}
// CHECK-NEXT: goto -> B5 !B17
// CHECK:  B5
// CHECK-NEXT: decl Temporary#4(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: store bind Local(__range1) [&Temporary#4(MaterializeTemporaryExpr)]  ;{{.*}}
// CHECK-NEXT: decl Local(__range1)  ;{{.*}}
// CHECK-NEXT: %14 = load Local(__range1)  ;{{.*}}
// CHECK-NEXT: %15 = deref %14  ;{{.*}}
// CHECK-NEXT: %16 = call language CHolder::begin [%15] throws  ;{{.*}}
// CHECK-NEXT: goto -> B6 !B15
// CHECK:  B6
// CHECK-NEXT: store init Local(__begin1) [%16]  ;{{.*}}
// CHECK-NEXT: decl Local(__begin1)  ;{{.*}}
// CHECK-NEXT: %17 = load Local(__range1)  ;{{.*}}
// CHECK-NEXT: %18 = deref %17  ;{{.*}}
// CHECK-NEXT: %19 = call language CHolder::end [%18] throws  ;{{.*}}
// CHECK-NEXT: goto -> B7 !B12
// CHECK:  B7
// CHECK-NEXT: store init Local(__end1) [%19]  ;{{.*}}
// CHECK-NEXT: decl Local(__end1)  ;{{.*}}
// CHECK-NEXT: goto -> B8
// CHECK:  B8
// CHECK-NEXT: %20 = load Local(__begin1)  ;{{.*}}
// CHECK-NEXT: %21 = load Local(__end1)  ;{{.*}}
// CHECK-NEXT: %22 = compute ne [%20, %21]  ;{{.*}}
// CHECK-NEXT: branch %22 -> B9 B11
// CHECK:  B9
// CHECK-NEXT: %24 = load Local(__begin1)  ;{{.*}}
// CHECK-NEXT: %25 = deref %24  ;{{.*}}
// CHECK-NEXT: %26 = addr %25  ;{{.*}}
// CHECK-NEXT: store bind Local(Each) [%26]  ;{{.*}}
// CHECK-NEXT: decl Local(Each)  ;{{.*}}
// CHECK-NEXT: %27 = load Local(Each)  ;{{.*}}
// CHECK-NEXT: %28 = deref %27  ;{{.*}}
// CHECK-NEXT: %29 = field %28 m_Value  ;{{.*}}
// CHECK-NEXT: %30 = load %29  ;{{.*}}
// CHECK-NEXT: %31 = load Local(Sum)  ;{{.*}}
// CHECK-NEXT: %32 = compute [%31, %30]  ;{{.*}}
// CHECK-NEXT: store assign Local(Sum) [%32]  ;{{.*}}
// CHECK-NEXT: scopeend Local(Each)  ;{{.*}}
// CHECK-NEXT: goto -> B10
// CHECK:  B10
// CHECK-NEXT: %33 = load Local(__begin1)  ;{{.*}}
// CHECK-NEXT: %34 = ptradd [%33, num]  ;{{.*}}
// CHECK-NEXT: store assign Local(__begin1) [%34]  ;{{.*}}
// CHECK-NEXT: goto -> B8
// CHECK:  B11
// CHECK-NEXT: scopeend Local(__end1)  ;{{.*}}
// CHECK-NEXT: scopeend Local(__begin1)  ;{{.*}}
// CHECK-NEXT: scopeend Local(__range1)  ;{{.*}}
// CHECK-NEXT: dtor Temporary#4(MaterializeTemporaryExpr) CHolder::~CHolder  ;{{.*}}
// CHECK-NEXT: expire Temporary#4(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: %23 = load Local(Sum)  ;{{.*}}
// CHECK-NEXT: ret [%23]  ;{{.*}}
// CHECK-NEXT: scopeend Local(Value)  ;{{.*}}
// CHECK-NEXT: dtor Temporary#2(MaterializeTemporaryExpr) CHolder::~CHolder  ;{{.*}}
// CHECK-NEXT: expire Temporary#2(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: scopeend Local(Object)  ;{{.*}}
// CHECK-NEXT: dtor Temporary#1(MaterializeTemporaryExpr) CHolder::~CHolder  ;{{.*}}
// CHECK-NEXT: expire Temporary#1(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: scopeend Local(Sum)  ;{{.*}}
// CHECK-NEXT: scopeend Local(Referring)  ;{{.*}}
// CHECK-NEXT: dtor Temporary#3(MaterializeTemporaryExpr) CObject::~CObject  ;{{.*}}
// CHECK-NEXT: expire Temporary#3(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: goto -> B24
// CHECK:  B12
// CHECK-NEXT: scopeend Local(__range1)  ;{{.*}}
// CHECK-NEXT: goto -> B13
// CHECK:  B13
// CHECK-NEXT: dtor Temporary#4(MaterializeTemporaryExpr) CHolder::~CHolder  ;{{.*}}
// CHECK-NEXT: expire Temporary#4(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: goto -> B14
// CHECK:  B14
// CHECK-NEXT: scopeend Local(__begin1)  ;{{.*}}
// CHECK-NEXT: goto -> B17
// CHECK:  B15
// CHECK-NEXT: scopeend Local(__range1)  ;{{.*}}
// CHECK-NEXT: goto -> B16
// CHECK:  B16
// CHECK-NEXT: dtor Temporary#4(MaterializeTemporaryExpr) CHolder::~CHolder  ;{{.*}}
// CHECK-NEXT: expire Temporary#4(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: goto -> B17
// CHECK:  B17
// CHECK-NEXT: scopeend Local(Sum)  ;{{.*}}
// CHECK-NEXT: goto -> B18
// CHECK:  B18
// CHECK-NEXT: dtor Temporary#3(MaterializeTemporaryExpr) CObject::~CObject  ;{{.*}}
// CHECK-NEXT: expire Temporary#3(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: goto -> B19
// CHECK:  B19
// CHECK-NEXT: scopeend Local(Referring)  ;{{.*}}
// CHECK-NEXT: goto -> B20
// CHECK:  B20
// CHECK-NEXT: dtor Temporary#2(MaterializeTemporaryExpr) CHolder::~CHolder  ;{{.*}}
// CHECK-NEXT: expire Temporary#2(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: goto -> B21
// CHECK:  B21
// CHECK-NEXT: scopeend Local(Value)  ;{{.*}}
// CHECK-NEXT: goto -> B22
// CHECK:  B22
// CHECK-NEXT: dtor Temporary#1(MaterializeTemporaryExpr) CHolder::~CHolder  ;{{.*}}
// CHECK-NEXT: expire Temporary#1(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: goto -> B23
// CHECK:  B23
// CHECK-NEXT: scopeend Local(Object)  ;{{.*}}
// CHECK-NEXT: goto -> B25
  const CObject &Object = fg_MakeHolder().m_Object;
  const int &Value = fg_MakeHolder().m_Value;
  CReferring Referring{CObject()};
  int Sum = Object.m_Value + Value + Referring.m_Object.m_Value;
  for (CObject &Each : fg_MakeHolder())
    Sum += Each.m_Value;
  return Sum;
}

// D13: a default argument's temporary used twice in one full expression is
// two objects, each destroyed once.
int fg_DefaultObject(const CObject & = CObject());
int fg_D13() { return fg_DefaultObject() + fg_DefaultObject(); }
// CHECK-LABEL: root fg_D13 function
// CHECK-NEXT: context 1 default-argument in 0
// CHECK-NEXT: context 2 default-argument in 0
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = default  throws  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B2 !B9
// CHECK:  B2
// CHECK-NEXT: decl Temporary#1(MaterializeTemporaryExpr)  ;{{.*}} ctx 1
// CHECK-NEXT: %2 = addr %1  ;{{.*}}
// CHECK-NEXT: %3 = call direct fg_DefaultObject [%2] throws  ;{{.*}}
// CHECK-NEXT: goto -> B3 !B7
// CHECK:  B3
// CHECK-NEXT: %4 = default  throws  ;{{.*}} ctx 2
// CHECK-NEXT: goto -> B4 !B7
// CHECK:  B4
// CHECK-NEXT: decl Temporary#2(MaterializeTemporaryExpr)  ;{{.*}} ctx 2
// CHECK-NEXT: %5 = addr %4  ;{{.*}}
// CHECK-NEXT: %6 = call direct fg_DefaultObject [%5] throws  ;{{.*}}
// CHECK-NEXT: goto -> B5 !B6
// CHECK:  B5
// CHECK-NEXT: %7 = compute [%3, %6]  ;{{.*}}
// CHECK-NEXT: ret [%7]  ;{{.*}}
// CHECK-NEXT: dtor Temporary#2(MaterializeTemporaryExpr) CObject::~CObject  ;{{.*}}
// CHECK-NEXT: expire Temporary#2(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: dtor Temporary#1(MaterializeTemporaryExpr) CObject::~CObject  ;{{.*}}
// CHECK-NEXT: expire Temporary#1(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: goto -> B8
// CHECK:  B6
// CHECK-NEXT: dtor Temporary#2(MaterializeTemporaryExpr) CObject::~CObject  ;{{.*}} ctx 2
// CHECK-NEXT: expire Temporary#2(MaterializeTemporaryExpr)  ;{{.*}} ctx 2
// CHECK-NEXT: goto -> B7
// CHECK:  B7
// CHECK-NEXT: dtor Temporary#1(MaterializeTemporaryExpr) CObject::~CObject  ;{{.*}} ctx 1
// CHECK-NEXT: expire Temporary#1(MaterializeTemporaryExpr)  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B9
// CHECK-LABEL: root fg_DefaultObject(#param0) default-argument
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: construct Temporary#1(MaterializeTemporaryExpr) CObject::CObject throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B5
// CHECK:  B2
// CHECK-NEXT: decl kept Temporary#1(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: goto -> B3
// CHECK:  B3
// CHECK-NEXT: ret [&Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}}
// CHECK-NEXT: goto -> B4

// D14: a coroutine destroyed at its initial or final suspension destroys the
// awaiter.
struct CAwaiterWithDestructor {
  bool await_ready() noexcept;
  void await_suspend(std::coroutine_handle<>) noexcept;
  void await_resume() noexcept;
  ~CAwaiterWithDestructor();
};
struct CDestroyedTask {
  struct promise_type {
// CHECK-LABEL: root CDestroyedTask::promise_type::promise_type function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
    CDestroyedTask get_return_object();
    CAwaiterWithDestructor initial_suspend() noexcept;
    CAwaiterWithDestructor final_suspend() noexcept;
    void unhandled_exception();
    void return_void();
  };
};
CDestroyedTask fg_D14() { co_return; }
// CHECK-LABEL: root fg_D14 function
// CHECK-NEXT: context 1 coroutine-part in 0
// CHECK-NEXT: context 2 coroutine-part in 0
// CHECK-NEXT: context 3 coroutine-part in 0
// CHECK-NEXT: context 4 coroutine-part in 0
// CHECK-NEXT: context 5 root in 0
// CHECK-NEXT: context 6 coroutine-part in 5
// CHECK-NEXT: context 7 coroutine-part in 0
// CHECK-NEXT: context 8 coroutine-part in 0
// CHECK-NEXT: context 9 coroutine-part in 0
// CHECK-NEXT: context 10 coroutine-part in 0
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = call language __builtin_coro_size  ;{{.*}} ctx 1
// CHECK-NEXT: %2 = call language operator new [%1] throws  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B2 !B25
// CHECK:  B2
// CHECK-NEXT: construct Local(__promise) CDestroyedTask::promise_type::promise_type  ;{{.*}} ctx 2
// CHECK-NEXT: decl frame Local(__promise)  ;{{.*}} ctx 2
// CHECK-NEXT: goto -> B3
// CHECK:  B3
// CHECK-NEXT: call language CDestroyedTask::promise_type::get_return_object [Local(__promise)] -> ReturnSlot throws  ;{{.*}} ctx 3
// CHECK-NEXT: goto -> B4 !B22
// CHECK:  B4
// CHECK-NEXT: rampret [obj ReturnSlot]  ;{{.*}} ctx 3
// CHECK-NEXT: goto -> B5
// CHECK:  B5
// CHECK-NEXT: call language CDestroyedTask::promise_type::initial_suspend [Local(__promise)] -> Temporary#1(MaterializeTemporaryExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: decl Temporary#1(MaterializeTemporaryExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: %3 = call language CAwaiterWithDestructor::await_ready [Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}} ctx 4
// CHECK-NEXT: branch %3 -> B7 B6
// CHECK:  B6
// CHECK-NEXT: %4 = call language __builtin_coro_frame  ;{{.*}} ctx 4
// CHECK-NEXT: call language std::coroutine_handle<CDestroyedTask::promise_type>::from_address [%4] -> Temporary#2(CallExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: decl Temporary#2(CallExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: construct Temporary#3(ImplicitCastExpr) std::coroutine_handle<>::coroutine_handle [obj Temporary#2(CallExpr)]  ;{{.*}} ctx 4
// CHECK-NEXT: decl Temporary#3(ImplicitCastExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: call language CAwaiterWithDestructor::await_suspend [Temporary#1(MaterializeTemporaryExpr), obj Temporary#3(ImplicitCastExpr)]  ;{{.*}} ctx 4
// CHECK-NEXT: suspend initial  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B7 ~B17
// CHECK:  B7
// CHECK-NEXT: call language CAwaiterWithDestructor::await_resume [Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}} ctx 4
// CHECK-NEXT: expire maybe Temporary#3(ImplicitCastExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: expire maybe Temporary#2(CallExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: dtor Temporary#1(MaterializeTemporaryExpr) CAwaiterWithDestructor::~CAwaiterWithDestructor  ;{{.*}} ctx 4
// CHECK-NEXT: expire Temporary#1(MaterializeTemporaryExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B8
// CHECK:  B8
// CHECK-NEXT: call language CDestroyedTask::promise_type::return_void [Local(__promise)] throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B9 !B10
// CHECK:  B9
// CHECK-NEXT: coret  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B11
// CHECK:  B10
// CHECK-NEXT: call language CDestroyedTask::promise_type::unhandled_exception [Local(__promise)] throws  ;{{.*}} ctx 7
// CHECK-NEXT: goto -> B11 !B25
// CHECK:  B11
// CHECK-NEXT: call language CDestroyedTask::promise_type::final_suspend [Local(__promise)] -> Temporary#4(MaterializeTemporaryExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: decl Temporary#4(MaterializeTemporaryExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: %5 = call language CAwaiterWithDestructor::await_ready [Temporary#4(MaterializeTemporaryExpr)]  ;{{.*}} ctx 8
// CHECK-NEXT: branch %5 -> B13 B12
// CHECK:  B12
// CHECK-NEXT: %6 = call language __builtin_coro_frame  ;{{.*}} ctx 8
// CHECK-NEXT: call language std::coroutine_handle<CDestroyedTask::promise_type>::from_address [%6] -> Temporary#5(CallExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: decl Temporary#5(CallExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: construct Temporary#6(ImplicitCastExpr) std::coroutine_handle<>::coroutine_handle [obj Temporary#5(CallExpr)]  ;{{.*}} ctx 8
// CHECK-NEXT: decl Temporary#6(ImplicitCastExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: call language CAwaiterWithDestructor::await_suspend [Temporary#4(MaterializeTemporaryExpr), obj Temporary#6(ImplicitCastExpr)]  ;{{.*}} ctx 8
// CHECK-NEXT: suspend final  ;{{.*}} ctx 8
// CHECK-NEXT: goto -> B13 ~B14
// CHECK:  B13
// CHECK-NEXT: call language CAwaiterWithDestructor::await_resume [Temporary#4(MaterializeTemporaryExpr)]  ;{{.*}} ctx 8
// CHECK-NEXT: expire maybe Temporary#6(ImplicitCastExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: expire maybe Temporary#5(CallExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: dtor Temporary#4(MaterializeTemporaryExpr) CAwaiterWithDestructor::~CAwaiterWithDestructor  ;{{.*}} ctx 8
// CHECK-NEXT: expire Temporary#4(MaterializeTemporaryExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: goto -> B20
// CHECK:  B14
// CHECK-NEXT: expire Temporary#6(ImplicitCastExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: goto -> B15
// CHECK:  B15
// CHECK-NEXT: expire Temporary#5(CallExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: goto -> B16
// CHECK:  B16
// CHECK-NEXT: dtor Temporary#4(MaterializeTemporaryExpr) CAwaiterWithDestructor::~CAwaiterWithDestructor  ;{{.*}} ctx 8
// CHECK-NEXT: expire Temporary#4(MaterializeTemporaryExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: goto -> B20
// CHECK:  B17
// CHECK-NEXT: expire Temporary#3(ImplicitCastExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B18
// CHECK:  B18
// CHECK-NEXT: expire Temporary#2(CallExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B19
// CHECK:  B19
// CHECK-NEXT: dtor Temporary#1(MaterializeTemporaryExpr) CAwaiterWithDestructor::~CAwaiterWithDestructor  ;{{.*}} ctx 4
// CHECK-NEXT: expire Temporary#1(MaterializeTemporaryExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B20
// CHECK:  B20
// CHECK-NEXT: scopeend Local(__promise)  ;{{.*}}
// CHECK-NEXT: goto -> B21
// CHECK:  B21
// CHECK-NEXT: %7 = call language __builtin_coro_frame  ;{{.*}} ctx 9
// CHECK-NEXT: %8 = call language __builtin_coro_free [%7]  ;{{.*}} ctx 9
// CHECK-NEXT: %9 = call language __builtin_coro_size  ;{{.*}} ctx 9
// CHECK-NEXT: call language operator delete [%8, %9]  ;{{.*}} ctx 9
// CHECK-NEXT: goto -> B24
// CHECK:  B22
// CHECK-NEXT: scopeend Local(__promise)  ;{{.*}} ctx 2
// CHECK-NEXT: goto -> B23
// CHECK:  B23
// CHECK-NEXT: %10 = call language __builtin_coro_frame  ;{{.*}} ctx 10
// CHECK-NEXT: %11 = call language __builtin_coro_free [%10]  ;{{.*}} ctx 10
// CHECK-NEXT: %12 = call language __builtin_coro_size  ;{{.*}} ctx 10
// CHECK-NEXT: call language operator delete [%11, %12]  ;{{.*}} ctx 10
// CHECK-NEXT: goto -> B25

// D15: a global's initializer makes it and doesn't destroy it.
CObject g_D15 = fg_Make();
// CHECK-LABEL: root g_D15 initializer
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: call direct fg_Make -> Global(g_D15) throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B3
CObject g_D15Constructed = CObject(1);
// CHECK-LABEL: root g_D15Constructed initializer
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: construct Global(g_D15Constructed) CObject::CObject [num] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B3

// D16: `new` stores a scalar, makes each element of braces, frees its
// storage when the initialization throws; `delete[]` destroys every element.
int **fg_D16(int *_pValue, unsigned long _Count) {
// CHECK-LABEL: root fg_D16 function
// CHECK-NEXT: context 1 filler in 0
// CHECK:  B0 entry
// CHECK-NEXT: param Local(_pValue) _pValue  ;{{.*}}
// CHECK-NEXT: decl Local(_pValue)  ;{{.*}}
// CHECK-NEXT: param Local(_Count) _Count  ;{{.*}}
// CHECK-NEXT: decl Local(_Count)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = call language operator new [num] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B27
// CHECK:  B2
// CHECK-NEXT: %2 = load Local(_pValue)  ;{{.*}}
// CHECK-NEXT: store init Heap#1(CXXNewExpr) [%2]  ;{{.*}}
// CHECK-NEXT: store init Local(ppValue) [&Heap#1(CXXNewExpr)]  ;{{.*}}
// CHECK-NEXT: decl Local(ppValue)  ;{{.*}}
// CHECK-NEXT: %3 = compute [num]  ;{{.*}}
// CHECK-NEXT: %4 = call language operator new[] [num] throws  ;{{.*}}
// CHECK-NEXT: goto -> B3 !B25
// CHECK:  B3
// CHECK-NEXT: %5 = load Local(_pValue)  ;{{.*}}
// CHECK-NEXT: %6 = deref %5  ;{{.*}}
// CHECK-NEXT: %7 = load %6  ;{{.*}}
// CHECK-NEXT: store init Heap#2(CXXNewExpr).Elem(0) [%7]  ;{{.*}}
// CHECK-NEXT: store init Heap#2(CXXNewExpr).Elem(1) [num]  ;{{.*}}
// CHECK-NEXT: store init Local(pValues) [&Heap#2(CXXNewExpr).Elem(0)]  ;{{.*}}
// CHECK-NEXT: decl Local(pValues)  ;{{.*}}
// CHECK-NEXT: %8 = compute [num]  ;{{.*}}
// CHECK-NEXT: %9 = call language operator new[] [num] throws  ;{{.*}}
// CHECK-NEXT: goto -> B4 !B24
// CHECK:  B4
// CHECK-NEXT: construct Heap#3(CXXNewExpr).Elem(0) CObject::CObject [num] throws  ;{{.*}}
// CHECK-NEXT: goto -> B5 !B21
// CHECK:  B5
// CHECK-NEXT: construct Heap#3(CXXNewExpr).Elem(1) CObject::CObject [num] throws  ;{{.*}}
// CHECK-NEXT: goto -> B6 !B18
// CHECK:  B6
// CHECK-NEXT: construct Heap#3(CXXNewExpr).Elem(*) CObject::CObject throws  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B7 !B15
// CHECK:  B7
// CHECK-NEXT: store init Local(pObjects) [&Heap#3(CXXNewExpr).Elem(0)]  ;{{.*}}
// CHECK-NEXT: decl Local(pObjects)  ;{{.*}}
// CHECK-NEXT: %10 = load Local(_Count)  ;{{.*}}
// CHECK-NEXT: %11 = call language operator new[] [num] throws  ;{{.*}}
// CHECK-NEXT: goto -> B8 !B14
// CHECK:  B8
// CHECK-NEXT: construct Heap#4(CXXNewExpr).Elem(*) CObject::CObject throws  ;{{.*}}
// CHECK-NEXT: goto -> B9 !B10
// CHECK:  B9
// CHECK-NEXT: store init Local(pMany) [&Heap#4(CXXNewExpr).Elem(0)]  ;{{.*}}
// CHECK-NEXT: decl Local(pMany)  ;{{.*}}
// CHECK-NEXT: %12 = load Local(pMany)  ;{{.*}}
// CHECK-NEXT: %13 = ptradd [%12, num]  ;{{.*}}
// CHECK-NEXT: %14 = deref %13  ;{{.*}}
// CHECK-NEXT: dtor %14 CObject::~CObject  ;{{.*}}
// CHECK-NEXT: %15 = ptradd [%12, num]  ;{{.*}}
// CHECK-NEXT: %16 = deref %15  ;{{.*}}
// CHECK-NEXT: endlife %16  ;{{.*}}
// CHECK-NEXT: call language operator delete[] [%12]  ;{{.*}}
// CHECK-NEXT: %17 = load Local(pObjects)  ;{{.*}}
// CHECK-NEXT: %18 = ptradd [%17, num]  ;{{.*}}
// CHECK-NEXT: %19 = deref %18  ;{{.*}}
// CHECK-NEXT: dtor %19 CObject::~CObject  ;{{.*}}
// CHECK-NEXT: %20 = ptradd [%17, num]  ;{{.*}}
// CHECK-NEXT: %21 = deref %20  ;{{.*}}
// CHECK-NEXT: endlife %21  ;{{.*}}
// CHECK-NEXT: call language operator delete[] [%17]  ;{{.*}}
// CHECK-NEXT: %22 = load Local(pValues)  ;{{.*}}
// CHECK-NEXT: %23 = ptradd [%22, num]  ;{{.*}}
// CHECK-NEXT: %24 = deref %23  ;{{.*}}
// CHECK-NEXT: endlife %24  ;{{.*}}
// CHECK-NEXT: call language operator delete[] [%22]  ;{{.*}}
// CHECK-NEXT: %25 = load Local(ppValue)  ;{{.*}}
// CHECK-NEXT: ret [%25]  ;{{.*}}
// CHECK-NEXT: scopeend Local(pMany)  ;{{.*}}
// CHECK-NEXT: scopeend Local(pObjects)  ;{{.*}}
// CHECK-NEXT: scopeend Local(pValues)  ;{{.*}}
// CHECK-NEXT: scopeend Local(ppValue)  ;{{.*}}
// CHECK-NEXT: goto -> B26
// CHECK:  B10
// CHECK-NEXT: scopeend Local(pObjects)  ;{{.*}}
// CHECK-NEXT: goto -> B11
// CHECK:  B11
// CHECK-NEXT: scopeend Local(pValues)  ;{{.*}}
// CHECK-NEXT: goto -> B12
// CHECK:  B12
// CHECK-NEXT: scopeend Local(ppValue)  ;{{.*}}
// CHECK-NEXT: goto -> B13
// CHECK:  B13
// CHECK-NEXT: call language operator delete[] [%11]  ;{{.*}}
// CHECK-NEXT: goto -> B27
// CHECK:  B14
// CHECK-NEXT: scopeend Local(pObjects)  ;{{.*}}
// CHECK-NEXT: goto -> B24
// CHECK:  B15
// CHECK-NEXT: scopeend Local(pValues)  ;{{.*}}
// CHECK-NEXT: goto -> B16
// CHECK:  B16
// CHECK-NEXT: scopeend Local(ppValue)  ;{{.*}}
// CHECK-NEXT: goto -> B17
// CHECK:  B17
// CHECK-NEXT: call language operator delete[] [%9]  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B27
// CHECK:  B18
// CHECK-NEXT: scopeend Local(pValues)  ;{{.*}}
// CHECK-NEXT: goto -> B19
// CHECK:  B19
// CHECK-NEXT: scopeend Local(ppValue)  ;{{.*}}
// CHECK-NEXT: goto -> B20
// CHECK:  B20
// CHECK-NEXT: call language operator delete[] [%9]  ;{{.*}}
// CHECK-NEXT: goto -> B27
// CHECK:  B21
// CHECK-NEXT: scopeend Local(pValues)  ;{{.*}}
// CHECK-NEXT: goto -> B22
// CHECK:  B22
// CHECK-NEXT: scopeend Local(ppValue)  ;{{.*}}
// CHECK-NEXT: goto -> B23
// CHECK:  B23
// CHECK-NEXT: call language operator delete[] [%9]  ;{{.*}}
// CHECK-NEXT: goto -> B27
// CHECK:  B24
// CHECK-NEXT: scopeend Local(pValues)  ;{{.*}}
// CHECK-NEXT: goto -> B25
// CHECK:  B25
// CHECK-NEXT: scopeend Local(ppValue)  ;{{.*}}
// CHECK-NEXT: goto -> B27
  int **ppValue = new int *(_pValue);
  int *pValues = new int[2]{*_pValue, 1};
  CObject *pObjects = new CObject[3]{1, 2};
  CObject *pMany = new CObject[_Count];
  delete[] pMany;
  delete[] pObjects;
  delete[] pValues;
  return ppValue;
}

// D17: a bound temporary that is a member of another temporary is part of
// it, destroyed with it.
struct CWithObject {
// CHECK-LABEL: root CWithObject::~CWithObject function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: dtor This.Field(m_Object) CObject::~CObject  ;{{.*}}
// CHECK-NEXT: goto -> B2
  CObject m_Object;
  int m_Value;
};
int fg_ReadWith(const CWithObject &);
void fg_D17() {
// CHECK-LABEL: root fg_D17 function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: construct Temporary#1(MaterializeTemporaryExpr).Field(m_Object) CObject::CObject throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B6
// CHECK:  B2
// CHECK-NEXT: decl Temporary#1(MaterializeTemporaryExpr).Field(m_Object)  ;{{.*}}
// CHECK-NEXT: store init Temporary#1(MaterializeTemporaryExpr).Field(m_Value) [num]  ;{{.*}}
// CHECK-NEXT: decl Temporary#1(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: %1 = call direct fg_ReadWith [&Temporary#1(MaterializeTemporaryExpr)] throws  ;{{.*}}
// CHECK-NEXT: goto -> B3 !B4
// CHECK:  B3
// CHECK-NEXT: dtor Temporary#1(MaterializeTemporaryExpr) CWithObject::~CWithObject  ;{{.*}}
// CHECK-NEXT: expire Temporary#1(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: call direct fg_Throws throws  ;{{.*}}
// CHECK-NEXT: goto -> B5 !B6
// CHECK:  B4
// CHECK-NEXT: dtor Temporary#1(MaterializeTemporaryExpr) CWithObject::~CWithObject  ;{{.*}}
// CHECK-NEXT: expire Temporary#1(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: goto -> B6
  fg_ReadWith(CWithObject{CObject(), 1});
  fg_Throws();
}

// D18: after a delegating constructor's target returns, the object is
// complete: an exception from the body destroys it.
struct CDelegating {
  CDelegating(int);
  CDelegating() : CDelegating(1) { fg_Throws(); }
// CHECK-LABEL: root CDelegating::CDelegating function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: construct This CDelegating::CDelegating [num] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B5
// CHECK:  B2
// CHECK-NEXT: initdone This  ;{{.*}}
// CHECK-NEXT: call direct fg_Throws throws  ;{{.*}}
// CHECK-NEXT: goto -> B4 !B3
// CHECK:  B3
// CHECK-NEXT: dtor This CDelegating::~CDelegating  ;{{.*}}
// CHECK-NEXT: goto -> B5
  ~CDelegating();
};

// D19: an explicit destructor call ends the object's lifetime.
void fg_D19(void *_pStorage, int *_pValue) {
// CHECK-LABEL: root fg_D19 function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(_pStorage) _pStorage  ;{{.*}}
// CHECK-NEXT: decl Local(_pStorage)  ;{{.*}}
// CHECK-NEXT: param Local(_pValue) _pValue  ;{{.*}}
// CHECK-NEXT: decl Local(_pValue)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(_pStorage)  ;{{.*}}
// CHECK-NEXT: %2 = call language operator new [num, %1]  ;{{.*}}
// CHECK-NEXT: %3 = deref %1  ;{{.*}}
// CHECK-NEXT: construct %3 CObject::CObject [num] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B4
// CHECK:  B2
// CHECK-NEXT: store init Local(pObject) [%1]  ;{{.*}}
// CHECK-NEXT: decl Local(pObject)  ;{{.*}}
// CHECK-NEXT: %4 = load Local(pObject)  ;{{.*}}
// CHECK-NEXT: %5 = deref %4  ;{{.*}}
// CHECK-NEXT: call direct CObject::~CObject [%5]  ;{{.*}}
// CHECK-NEXT: endlife %5  ;{{.*}}
// CHECK-NEXT: %6 = load Local(_pValue)  ;{{.*}}
// CHECK-NEXT: %7 = deref %6  ;{{.*}}
// CHECK-NEXT: endlife %7  ;{{.*}}
// CHECK-NEXT: scopeend Local(pObject)  ;{{.*}}
// CHECK-NEXT: goto -> B3
  CObject *pObject = new (_pStorage) CObject(1);
  pObject->~CObject();
  using CInt = int;
  _pValue->~CInt();
}

// D20: a C-style cast that also removes const says so.
void fg_D20(const int *_pValue, const void *_pAny, const char *_pChars) {
// CHECK-LABEL: root fg_D20 function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(_pValue) _pValue  ;{{.*}}
// CHECK-NEXT: decl Local(_pValue)  ;{{.*}}
// CHECK-NEXT: param Local(_pAny) _pAny  ;{{.*}}
// CHECK-NEXT: decl Local(_pAny)  ;{{.*}}
// CHECK-NEXT: param Local(_pChars) _pChars  ;{{.*}}
// CHECK-NEXT: decl Local(_pChars)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(_pValue)  ;{{.*}}
// CHECK-NEXT: %2 = ptr bits [%1]  ;{{.*}}
// CHECK-NEXT: %3 = ptr unconst [%2]  ;{{.*}}
// CHECK-NEXT: store init Local(pChars) [%3]  ;{{.*}}
// CHECK-NEXT: decl Local(pChars)  ;{{.*}}
// CHECK-NEXT: %4 = load Local(_pAny)  ;{{.*}}
// CHECK-NEXT: %5 = ptr bits [%4]  ;{{.*}}
// CHECK-NEXT: %6 = ptr unconst [%5]  ;{{.*}}
// CHECK-NEXT: store init Local(pValue) [%6]  ;{{.*}}
// CHECK-NEXT: decl Local(pValue)  ;{{.*}}
// CHECK-NEXT: %7 = load Local(_pChars)  ;{{.*}}
// CHECK-NEXT: %8 = ptr bits [%7]  ;{{.*}}
// CHECK-NEXT: %9 = ptr unconst [%8]  ;{{.*}}
// CHECK-NEXT: store init Local(pAny) [%9]  ;{{.*}}
// CHECK-NEXT: decl Local(pAny)  ;{{.*}}
// CHECK-NEXT: %10 = load Local(pChars)  ;{{.*}}
// CHECK-NEXT: %11 = ptr bits [%10]  ;{{.*}}
// CHECK-NEXT: %12 = ptr const [%11]  ;{{.*}}
// CHECK-NEXT: call direct fg_Use [%12] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B6
// CHECK:  B2
// CHECK-NEXT: %13 = load Local(pValue)  ;{{.*}}
// CHECK-NEXT: %14 = ptr bits [%13]  ;{{.*}}
// CHECK-NEXT: %15 = ptr const [%14]  ;{{.*}}
// CHECK-NEXT: call direct fg_Use [%15] throws  ;{{.*}}
// CHECK-NEXT: goto -> B3 !B6
// CHECK:  B3
// CHECK-NEXT: %16 = load Local(pAny)  ;{{.*}}
// CHECK-NEXT: %17 = ptr const [%16]  ;{{.*}}
// CHECK-NEXT: call direct fg_Use [%17] throws  ;{{.*}}
// CHECK-NEXT: goto -> B4 !B6
// CHECK:  B4
// CHECK-NEXT: %18 = load Local(pValue)  ;{{.*}}
// CHECK-NEXT: %19 = ptr bits [%18]  ;{{.*}}
// CHECK-NEXT: %20 = ptr const [%19]  ;{{.*}}
// CHECK-NEXT: call direct fg_Use [%20] throws  ;{{.*}}
// CHECK-NEXT: goto -> B5 !B6
// CHECK:  B5
// CHECK-NEXT: scopeend Local(pAny)  ;{{.*}}
// CHECK-NEXT: scopeend Local(pValue)  ;{{.*}}
// CHECK-NEXT: scopeend Local(pChars)  ;{{.*}}
// CHECK-NEXT: goto -> B9
// CHECK:  B6
// CHECK-NEXT: scopeend Local(pAny)  ;{{.*}}
// CHECK-NEXT: goto -> B7
// CHECK:  B7
// CHECK-NEXT: scopeend Local(pValue)  ;{{.*}}
// CHECK-NEXT: goto -> B8
// CHECK:  B8
// CHECK-NEXT: scopeend Local(pChars)  ;{{.*}}
// CHECK-NEXT: goto -> B10
  char *pChars = (char *)_pValue;
  int *pValue = (int *)_pAny;
  void *pAny = (void *)_pChars;
  fg_Use(pChars);
  fg_Use(pValue);
  fg_Use(pAny);
  fg_Use((const void *)pValue);
}

// D22: the exception object ends where its handler does, a by-value catch
// parameter is copied by its constructor, a destructor that can throw has
// its edge on the normal path, an inlined lambda's by-value parameters end,
// a trivially destructible argument object is made and ends, the unwind
// chain is in the order of declaration, a virtual base is made and destroyed
// only by the most derived object, a member pointer's value is the operand
// of `.*`.
struct CThrowingDestructor {
// CHECK-LABEL: root CThrowingDestructor::CThrowingDestructor function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
  ~CThrowingDestructor() noexcept(false);
};
struct CVirtualBase {
  CVirtualBase();
  ~CVirtualBase();
};
struct CWithVirtualBase : virtual CVirtualBase {
  CObject m_Object;
  CWithVirtualBase() : m_Object(1) {}
// CHECK-LABEL: root CWithVirtualBase::CWithVirtualBase function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: goto -> B4 B2
// CHECK:  B2
// CHECK-NEXT: construct This.Base(CVirtualBase) CVirtualBase::CVirtualBase throws  ;{{.*}}
// CHECK-NEXT: goto -> B3 !B8
// CHECK:  B3
// CHECK-NEXT: initdone This.Base(CVirtualBase)  ;{{.*}}
// CHECK-NEXT: goto -> B4
// CHECK:  B4
// CHECK-NEXT: construct This.Field(m_Object) CObject::CObject [num] throws  ;{{.*}}
// CHECK-NEXT: goto -> B5 !B6
// CHECK:  B5
// CHECK-NEXT: initdone This.Field(m_Object)  ;{{.*}}
// CHECK-NEXT: goto -> B7
// CHECK:  B6
// CHECK-NEXT: dtor maybe This.Base(CVirtualBase) CVirtualBase::~CVirtualBase  ;{{.*}}
// CHECK-NEXT: goto -> B8
  ~CWithVirtualBase() {}
// CHECK-LABEL: root CWithVirtualBase::~CWithVirtualBase function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: dtor This.Field(m_Object) CObject::~CObject  ;{{.*}}
// CHECK-NEXT: goto -> B2 B3
// CHECK:  B2
// CHECK-NEXT: dtor This.Base(CVirtualBase) CVirtualBase::~CVirtualBase  ;{{.*}}
// CHECK-NEXT: goto -> B3
};
int fg_TakesPlain(CPlain);
int *fg_D22(int _Selector, int *CPlain::*_pMember, CPlain _Plain) {
// CHECK-LABEL: root fg_D22 function
// CHECK-NEXT: context 1 inlined-lambda in 0
// CHECK:  B0 entry
// CHECK-NEXT: param Local(_Selector) _Selector  ;{{.*}}
// CHECK-NEXT: decl Local(_Selector)  ;{{.*}}
// CHECK-NEXT: param Local(_pMember) _pMember  ;{{.*}}
// CHECK-NEXT: decl Local(_pMember)  ;{{.*}}
// CHECK-NEXT: param Local(_Plain) _Plain  ;{{.*}}
// CHECK-NEXT: decl Local(_Plain)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: construct Exception#1(CXXThrowExpr) CObject::CObject [num] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B3
// CHECK:  B2
// CHECK-NEXT: decl Exception#1(CXXThrowExpr)  ;{{.*}}
// CHECK-NEXT: throw Exception#1(CXXThrowExpr) throws  ;{{.*}}
// CHECK-NEXT: goto -> !B3
// CHECK:  B3
// CHECK-NEXT: dispatch -> B4 !B27
// CHECK:  B4
// CHECK-NEXT: catchparam Local(Caught)  ;{{.*}}
// CHECK-NEXT: construct Local(Caught) CObject::CObject [unknown] throws  ;{{.*}}
// CHECK-NEXT: goto -> B5 !B27
// CHECK:  B5
// CHECK-NEXT: decl Local(Caught)  ;{{.*}}
// CHECK-NEXT: %1 = load Local(Caught).Field(m_Value)  ;{{.*}}
// CHECK-NEXT: store assign Global(g_Value) [%1]  ;{{.*}}
// CHECK-NEXT: dtor Local(Caught) CObject::~CObject  ;{{.*}}
// CHECK-NEXT: scopeend Local(Caught)  ;{{.*}}
// CHECK-NEXT: goto -> B6
// CHECK:  B6
// CHECK-NEXT: dtor maybe Exception#1(CXXThrowExpr) CObject::~CObject  ;{{.*}}
// CHECK-NEXT: expire maybe Exception#1(CXXThrowExpr)  ;{{.*}}
// CHECK-NEXT: goto -> B7
// CHECK:  B7
// CHECK-NEXT: construct Local(Throwing) CThrowingDestructor::CThrowingDestructor  ;{{.*}}
// CHECK-NEXT: decl Local(Throwing)  ;{{.*}}
// CHECK-NEXT: %2 = ptr bits [&Local(Throwing)]  ;{{.*}}
// CHECK-NEXT: %3 = ptr const [%2]  ;{{.*}}
// CHECK-NEXT: call direct fg_Use [%3] throws  ;{{.*}}
// CHECK-NEXT: goto -> B8 !B25
// CHECK:  B8
// CHECK-NEXT: dtor Local(Throwing) CThrowingDestructor::~CThrowingDestructor throws  ;{{.*}}
// CHECK-NEXT: goto -> B9 !B24
// CHECK:  B9
// CHECK-NEXT: scopeend Local(Throwing)  ;{{.*}}
// CHECK-NEXT: mkclosure Temporary#2(MaterializeTemporaryExpr) <anonymous>  ;{{.*}}
// CHECK-NEXT: decl Temporary#2(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: construct Temporary#3(CXXFunctionalCastExpr) CObject::CObject [num] throws  ;{{.*}}
// CHECK-NEXT: goto -> B10 !B23
// CHECK:  B10
// CHECK-NEXT: decl Temporary#3(CXXFunctionalCastExpr)  ;{{.*}}
// CHECK-NEXT: goto -> B11
// CHECK:  B11
// CHECK-NEXT: %4 = ptr bits [&Temporary#3(CXXFunctionalCastExpr)]  ;{{.*}} ctx 1
// CHECK-NEXT: %5 = ptr const [%4]  ;{{.*}} ctx 1
// CHECK-NEXT: call direct fg_Use [%5] throws  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B12 !B22
// CHECK:  B12
// CHECK-NEXT: dtor Temporary#3(CXXFunctionalCastExpr) CObject::~CObject  ;{{.*}}
// CHECK-NEXT: expire Temporary#3(CXXFunctionalCastExpr)  ;{{.*}}
// CHECK-NEXT: expire Temporary#2(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: store init Temporary#4(InitListExpr).Field(m_pValue) [&Global(g_Value)]  ;{{.*}}
// CHECK-NEXT: decl Temporary#4(InitListExpr)  ;{{.*}}
// CHECK-NEXT: %6 = call direct fg_TakesPlain [obj Temporary#4(InitListExpr)] throws  ;{{.*}}
// CHECK-NEXT: goto -> B13 !B21
// CHECK:  B13
// CHECK-NEXT: expire Temporary#4(InitListExpr)  ;{{.*}}
// CHECK-NEXT: %7 = load Local(_Selector)  ;{{.*}}
// CHECK-NEXT: switch %7 -> B14 B19
// CHECK:  B14
// CHECK-NEXT: construct Local(Inside) CObject::CObject throws  ;{{.*}}
// CHECK-NEXT: goto -> B15 !B18
// CHECK:  B15
// CHECK-NEXT: decl Local(Inside)  ;{{.*}}
// CHECK-NEXT: %8 = load Local(Inside).Field(m_Value)  ;{{.*}}
// CHECK-NEXT: store assign Local(Before) [%8]  ;{{.*}}
// CHECK-NEXT: %9 = ptr bits [&Local(Before)]  ;{{.*}}
// CHECK-NEXT: %10 = ptr const [%9]  ;{{.*}}
// CHECK-NEXT: call direct fg_Use [%10] throws  ;{{.*}}
// CHECK-NEXT: goto -> B16 !B17
// CHECK:  B16
// CHECK-NEXT: dtor Local(Inside) CObject::~CObject  ;{{.*}}
// CHECK-NEXT: scopeend Local(Inside)  ;{{.*}}
// CHECK-NEXT: scopeend Local(Before)  ;{{.*}}
// CHECK-NEXT: goto -> B20
// CHECK:  B17
// CHECK-NEXT: dtor Local(Inside) CObject::~CObject  ;{{.*}}
// CHECK-NEXT: scopeend Local(Inside)  ;{{.*}}
// CHECK-NEXT: goto -> B18
// CHECK:  B18
// CHECK-NEXT: scopeend maybe Local(Before)  ;{{.*}}
// CHECK-NEXT: goto -> B27
// CHECK:  B19
// CHECK-NEXT: scopeend Local(Before)  ;{{.*}}
// CHECK-NEXT: goto -> B20
// CHECK:  B20
// CHECK-NEXT: %11 = load Local(_pMember)  ;{{.*}}
// CHECK-NEXT: %12 = field &Local(_Plain) [%11]  ;{{.*}}
// CHECK-NEXT: %13 = load %12  ;{{.*}}
// CHECK-NEXT: ret [%13]  ;{{.*}}
// CHECK-NEXT: goto -> B26
// CHECK:  B21
// CHECK-NEXT: expire Temporary#4(InitListExpr)  ;{{.*}}
// CHECK-NEXT: goto -> B27
// CHECK:  B22
// CHECK-NEXT: dtor Temporary#3(CXXFunctionalCastExpr) CObject::~CObject  ;{{.*}}
// CHECK-NEXT: expire Temporary#3(CXXFunctionalCastExpr)  ;{{.*}}
// CHECK-NEXT: goto -> B23
// CHECK:  B23
// CHECK-NEXT: expire Temporary#2(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: goto -> B27
// CHECK:  B24
// CHECK-NEXT: scopeend Local(Throwing)  ;{{.*}}
// CHECK-NEXT: goto -> B27
// CHECK:  B25
// CHECK-NEXT: dtor Local(Throwing) CThrowingDestructor::~CThrowingDestructor  ;{{.*}}
// CHECK-NEXT: scopeend Local(Throwing)  ;{{.*}}
// CHECK-NEXT: goto -> B27
  try {
    throw CObject(1);
  } catch (CObject Caught) {
    g_Value = Caught.m_Value;
  }
  {
    CThrowingDestructor Throwing;
    fg_Use(&Throwing);
  }
  [](CObject _Object) { fg_Use(&_Object); }(CObject(2));
  fg_TakesPlain({&g_Value});
  switch (_Selector) {
    int Before;
  case 1: {
    CObject Inside;
    Before = Inside.m_Value;
    fg_Use(&Before);
    break;
  }
  default:
    break;
  }
  return _Plain.*_pMember;
}

// D22, the coroutines: the result declaration ends on the normal path, an
// allocation that fails returns get_return_object_on_allocation_failure's
// result, an exception from the prologue frees the frame, one from the
// initial await_resume goes to unhandled_exception, the original by-value
// parameters end when the ramp returns.
struct CResult {
// CHECK-LABEL: root CResult::CResult function
// CHECK:  B0 entry
// CHECK-NEXT: param ParamReferent(#param0)  ;{{.*}}
// CHECK-NEXT: goto -> B1
  CResult();
  ~CResult();
};
struct CThrowingInitial {
  bool await_ready() noexcept;
  void await_suspend(std::coroutine_handle<>) noexcept;
  void await_resume();
};
struct CAllocatingTask {
  CAllocatingTask(CResult);
  struct promise_type {
// CHECK-LABEL: root CAllocatingTask::promise_type::promise_type function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
    CResult get_return_object();
    static CResult get_return_object_on_allocation_failure();
    CThrowingInitial initial_suspend();
    std::suspend_always final_suspend() noexcept;
    void unhandled_exception();
    void return_void();
  };
};
CAllocatingTask fg_D22Coroutine(CObject _Object) {
// CHECK-LABEL: root fg_D22Coroutine function
// CHECK-NEXT: context 1 coroutine-part in 0
// CHECK-NEXT: context 2 coroutine-part in 0
// CHECK-NEXT: context 3 coroutine-part in 0
// CHECK-NEXT: context 4 coroutine-part in 0
// CHECK-NEXT: context 5 coroutine-part in 0
// CHECK-NEXT: context 6 coroutine-part in 0
// CHECK-NEXT: context 7 coroutine-part in 0
// CHECK-NEXT: context 8 root in 0
// CHECK-NEXT: context 9 coroutine-part in 8
// CHECK-NEXT: context 10 coroutine-part in 0
// CHECK-NEXT: context 11 coroutine-part in 0
// CHECK-NEXT: context 12 coroutine-part in 0
// CHECK-NEXT: context 13 coroutine-part in 0
// CHECK:  B0 entry
// CHECK-NEXT: param Local(_Object) _Object  ;{{.*}}
// CHECK-NEXT: decl Local(_Object)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = call language __builtin_coro_size  ;{{.*}} ctx 1
// CHECK-NEXT: %2 = call language operator new [%1, &Global(nothrow)]  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B2
// CHECK:  B2
// CHECK-NEXT: goto -> B3 B40
// CHECK:  B3
// CHECK-NEXT: construct Local(_Object') CObject::CObject [&Local(_Object)] throws  ;{{.*}} ctx 3
// CHECK-NEXT: goto -> B4 !B39
// CHECK:  B4
// CHECK-NEXT: decl frame Local(_Object')  ;{{.*}} ctx 3
// CHECK-NEXT: goto -> B5
// CHECK:  B5
// CHECK-NEXT: construct Local(__promise) CAllocatingTask::promise_type::promise_type  ;{{.*}} ctx 4
// CHECK-NEXT: decl frame Local(__promise)  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B6
// CHECK:  B6
// CHECK-NEXT: call language CAllocatingTask::promise_type::get_return_object [Local(__promise)] -> Local(__coro_gro) throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B7 !B37
// CHECK:  B7
// CHECK-NEXT: decl Local(__coro_gro)  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B8
// CHECK:  B8
// CHECK-NEXT: construct Temporary#2(CXXBindTemporaryExpr) CResult::CResult [&Local(__coro_gro)]  ;{{.*}} ctx 6
// CHECK-NEXT: decl Temporary#2(CXXBindTemporaryExpr)  ;{{.*}} ctx 6
// CHECK-NEXT: construct ReturnSlot CAllocatingTask::CAllocatingTask [obj Temporary#2(CXXBindTemporaryExpr)] throws  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B9 !B34
// CHECK:  B9
// CHECK-NEXT: rampret [obj ReturnSlot]  ;{{.*}} ctx 6
// CHECK-NEXT: dtor Temporary#2(CXXBindTemporaryExpr) CResult::~CResult  ;{{.*}} ctx 6
// CHECK-NEXT: expire Temporary#2(CXXBindTemporaryExpr)  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B10
// CHECK:  B10
// CHECK-NEXT: dtor Local(__coro_gro) CResult::~CResult  ;{{.*}}
// CHECK-NEXT: scopeend Local(__coro_gro)  ;{{.*}}
// CHECK-NEXT: dtor Local(_Object) CObject::~CObject  ;{{.*}}
// CHECK-NEXT: scopeend Local(_Object)  ;{{.*}}
// CHECK-NEXT: goto -> B11
// CHECK:  B11
// CHECK-NEXT: call language CAllocatingTask::promise_type::initial_suspend [Local(__promise)] -> Temporary#3(MaterializeTemporaryExpr) throws  ;{{.*}} ctx 7
// CHECK-NEXT: goto -> B12 !B37
// CHECK:  B12
// CHECK-NEXT: decl Temporary#3(MaterializeTemporaryExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: %3 = call language CThrowingInitial::await_ready [Temporary#3(MaterializeTemporaryExpr)]  ;{{.*}} ctx 7
// CHECK-NEXT: branch %3 -> B14 B13
// CHECK:  B13
// CHECK-NEXT: %4 = call language __builtin_coro_frame  ;{{.*}} ctx 7
// CHECK-NEXT: call language std::coroutine_handle<CAllocatingTask::promise_type>::from_address [%4] -> Temporary#4(CallExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: decl Temporary#4(CallExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: construct Temporary#5(ImplicitCastExpr) std::coroutine_handle<>::coroutine_handle [obj Temporary#4(CallExpr)]  ;{{.*}} ctx 7
// CHECK-NEXT: decl Temporary#5(ImplicitCastExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: call language CThrowingInitial::await_suspend [Temporary#3(MaterializeTemporaryExpr), obj Temporary#5(ImplicitCastExpr)]  ;{{.*}} ctx 7
// CHECK-NEXT: suspend initial  ;{{.*}} ctx 7
// CHECK-NEXT: goto -> B14 ~B29
// CHECK:  B14
// CHECK-NEXT: call language CThrowingInitial::await_resume [Temporary#3(MaterializeTemporaryExpr)] throws  ;{{.*}} ctx 7
// CHECK-NEXT: goto -> B15 !B19
// CHECK:  B15
// CHECK-NEXT: expire maybe Temporary#5(ImplicitCastExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: expire maybe Temporary#4(CallExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: expire Temporary#3(MaterializeTemporaryExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: goto -> B16
// CHECK:  B16
// CHECK-NEXT: %5 = ptr bits [&Local(_Object')]  ;{{.*}} ctx 8
// CHECK-NEXT: %6 = ptr const [%5]  ;{{.*}} ctx 8
// CHECK-NEXT: call direct fg_Use [%6] throws  ;{{.*}} ctx 8
// CHECK-NEXT: goto -> B17 !B22
// CHECK:  B17
// CHECK-NEXT: call language CAllocatingTask::promise_type::return_void [Local(__promise)] throws  ;{{.*}} ctx 8
// CHECK-NEXT: goto -> B18 !B22
// CHECK:  B18
// CHECK-NEXT: coret  ;{{.*}} ctx 8
// CHECK-NEXT: goto -> B23
// CHECK:  B19
// CHECK-NEXT: expire maybe Temporary#5(ImplicitCastExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: goto -> B20
// CHECK:  B20
// CHECK-NEXT: expire maybe Temporary#4(CallExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: goto -> B21
// CHECK:  B21
// CHECK-NEXT: expire Temporary#3(MaterializeTemporaryExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: goto -> B22
// CHECK:  B22
// CHECK-NEXT: call language CAllocatingTask::promise_type::unhandled_exception [Local(__promise)] throws  ;{{.*}} ctx 10
// CHECK-NEXT: goto -> B23 !B46
// CHECK:  B23
// CHECK-NEXT: call language CAllocatingTask::promise_type::final_suspend [Local(__promise)] -> Temporary#6(MaterializeTemporaryExpr)  ;{{.*}} ctx 11
// CHECK-NEXT: decl Temporary#6(MaterializeTemporaryExpr)  ;{{.*}} ctx 11
// CHECK-NEXT: %7 = call language std::suspend_always::await_ready [Temporary#6(MaterializeTemporaryExpr)]  ;{{.*}} ctx 11
// CHECK-NEXT: branch %7 -> B25 B24
// CHECK:  B24
// CHECK-NEXT: %8 = call language __builtin_coro_frame  ;{{.*}} ctx 11
// CHECK-NEXT: call language std::coroutine_handle<CAllocatingTask::promise_type>::from_address [%8] -> Temporary#7(CallExpr)  ;{{.*}} ctx 11
// CHECK-NEXT: decl Temporary#7(CallExpr)  ;{{.*}} ctx 11
// CHECK-NEXT: construct Temporary#8(ImplicitCastExpr) std::coroutine_handle<>::coroutine_handle [obj Temporary#7(CallExpr)]  ;{{.*}} ctx 11
// CHECK-NEXT: decl Temporary#8(ImplicitCastExpr)  ;{{.*}} ctx 11
// CHECK-NEXT: call language std::suspend_always::await_suspend [Temporary#6(MaterializeTemporaryExpr), obj Temporary#8(ImplicitCastExpr)]  ;{{.*}} ctx 11
// CHECK-NEXT: suspend final  ;{{.*}} ctx 11
// CHECK-NEXT: goto -> B25 ~B26
// CHECK:  B25
// CHECK-NEXT: call language std::suspend_always::await_resume [Temporary#6(MaterializeTemporaryExpr)]  ;{{.*}} ctx 11
// CHECK-NEXT: expire maybe Temporary#8(ImplicitCastExpr)  ;{{.*}} ctx 11
// CHECK-NEXT: expire maybe Temporary#7(CallExpr)  ;{{.*}} ctx 11
// CHECK-NEXT: expire Temporary#6(MaterializeTemporaryExpr)  ;{{.*}} ctx 11
// CHECK-NEXT: goto -> B32
// CHECK:  B26
// CHECK-NEXT: expire Temporary#8(ImplicitCastExpr)  ;{{.*}} ctx 11
// CHECK-NEXT: goto -> B27
// CHECK:  B27
// CHECK-NEXT: expire Temporary#7(CallExpr)  ;{{.*}} ctx 11
// CHECK-NEXT: goto -> B28
// CHECK:  B28
// CHECK-NEXT: expire Temporary#6(MaterializeTemporaryExpr)  ;{{.*}} ctx 11
// CHECK-NEXT: goto -> B32
// CHECK:  B29
// CHECK-NEXT: expire Temporary#5(ImplicitCastExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: goto -> B30
// CHECK:  B30
// CHECK-NEXT: expire Temporary#4(CallExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: goto -> B31
// CHECK:  B31
// CHECK-NEXT: expire Temporary#3(MaterializeTemporaryExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: goto -> B32
// CHECK:  B32
// CHECK-NEXT: scopeend Local(__promise)  ;{{.*}}
// CHECK-NEXT: dtor Local(_Object') CObject::~CObject  ;{{.*}}
// CHECK-NEXT: scopeend Local(_Object')  ;{{.*}}
// CHECK-NEXT: goto -> B33
// CHECK:  B33
// CHECK-NEXT: %9 = call language __builtin_coro_frame  ;{{.*}} ctx 12
// CHECK-NEXT: %10 = call language __builtin_coro_free [%9]  ;{{.*}} ctx 12
// CHECK-NEXT: %11 = call language __builtin_coro_size  ;{{.*}} ctx 12
// CHECK-NEXT: call language operator delete [%10, %11]  ;{{.*}} ctx 12
// CHECK-NEXT: goto -> B45
// CHECK:  B34
// CHECK-NEXT: dtor Local(_Object') CObject::~CObject  ;{{.*}} ctx 3
// CHECK-NEXT: scopeend Local(_Object')  ;{{.*}} ctx 3
// CHECK-NEXT: goto -> B35
// CHECK:  B35
// CHECK-NEXT: dtor Temporary#2(CXXBindTemporaryExpr) CResult::~CResult  ;{{.*}} ctx 6
// CHECK-NEXT: expire Temporary#2(CXXBindTemporaryExpr)  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B36
// CHECK:  B36
// CHECK-NEXT: dtor Local(__coro_gro) CResult::~CResult  ;{{.*}} ctx 5
// CHECK-NEXT: scopeend Local(__coro_gro)  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B38
// CHECK:  B37
// CHECK-NEXT: dtor Local(_Object') CObject::~CObject  ;{{.*}} ctx 3
// CHECK-NEXT: scopeend Local(_Object')  ;{{.*}} ctx 3
// CHECK-NEXT: goto -> B38
// CHECK:  B38
// CHECK-NEXT: scopeend Local(__promise)  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B39
// CHECK:  B39
// CHECK-NEXT: %12 = call language __builtin_coro_frame  ;{{.*}} ctx 13
// CHECK-NEXT: %13 = call language __builtin_coro_free [%12]  ;{{.*}} ctx 13
// CHECK-NEXT: %14 = call language __builtin_coro_size  ;{{.*}} ctx 13
// CHECK-NEXT: call language operator delete [%13, %14]  ;{{.*}} ctx 13
// CHECK-NEXT: goto -> B46
// CHECK:  B40
// CHECK-NEXT: call language CAllocatingTask::promise_type::get_return_object_on_allocation_failure -> Temporary#1(CXXBindTemporaryExpr) throws  ;{{.*}} ctx 2
// CHECK-NEXT: goto -> B41 !B46
// CHECK:  B41
// CHECK-NEXT: decl Temporary#1(CXXBindTemporaryExpr)  ;{{.*}} ctx 2
// CHECK-NEXT: construct ReturnSlot CAllocatingTask::CAllocatingTask [obj Temporary#1(CXXBindTemporaryExpr)] throws  ;{{.*}} ctx 2
// CHECK-NEXT: goto -> B42 !B44
// CHECK:  B42
// CHECK-NEXT: rampret [obj ReturnSlot]  ;{{.*}} ctx 2
// CHECK-NEXT: dtor Temporary#1(CXXBindTemporaryExpr) CResult::~CResult  ;{{.*}} ctx 2
// CHECK-NEXT: expire Temporary#1(CXXBindTemporaryExpr)  ;{{.*}} ctx 2
// CHECK-NEXT: goto -> B43
// CHECK:  B43
// CHECK-NEXT: dtor Local(_Object) CObject::~CObject  ;{{.*}}
// CHECK-NEXT: scopeend Local(_Object)  ;{{.*}}
// CHECK-NEXT: goto -> B45
// CHECK:  B44
// CHECK-NEXT: dtor Temporary#1(CXXBindTemporaryExpr) CResult::~CResult  ;{{.*}} ctx 2
// CHECK-NEXT: expire Temporary#1(CXXBindTemporaryExpr)  ;{{.*}} ctx 2
// CHECK-NEXT: goto -> B46
  fg_Use(&_Object);
  co_return;
}

// §3: an expansion statement is an `unknown` in its place, of every local it
// names.
void fg_Expansion(int _Value, int *_pValue) {
// CHECK-LABEL: root fg_Expansion function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(_Value) _Value  ;{{.*}}
// CHECK-NEXT: decl Local(_Value)  ;{{.*}}
// CHECK-NEXT: param Local(_pValue) _pValue  ;{{.*}}
// CHECK-NEXT: decl Local(_pValue)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = unknown CXXExpansionStmtInstantiation [&Local(_pValue), &Local(_Value)]  ;{{.*}}
// CHECK-NEXT: %2 = load Local(_pValue)  ;{{.*}}
// CHECK-NEXT: %3 = ptr bits [%2]  ;{{.*}}
// CHECK-NEXT: %4 = ptr const [%3]  ;{{.*}}
// CHECK-NEXT: call direct fg_Use [%4] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B3
  template for (auto Each : {_Value, 2}) {
    *_pValue = Each;
    fg_Use(&Each);
  }
  fg_Use(_pValue);
}

