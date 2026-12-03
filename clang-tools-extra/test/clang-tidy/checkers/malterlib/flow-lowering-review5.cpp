// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: dump}}" %s -- -std=c++2c -Wno-vla-cxx-extension -I %S/Inputs 2>/dev/null | FileCheck %s --enable-var-scope

// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: count}}" %s -- -std=c++2c -Wno-vla-cxx-extension -I %S/Inputs 2>/dev/null | FileCheck %s --check-prefix=COUNT
// COUNT-DAG: lowering-refused 2 a function-try-block of a constructor or a destructor
// COUNT-DAG: lowering-refused 2 a jump out of or into a statement expression
// COUNT-DAG: lowering-refused 1 the address of a label
// COUNT-DAG: lowering-refused 3 a designated initializer of an array element
// COUNT-NOT: lowering-verify {{[0-9]+}} 
// COUNT: lowering-verify-roots
// The fifth review of the lowering (O1 to O7, L1 to L5), each case named by
// it, with the spelling it is paired with. Roots outside the supported subset
// are refused, with the reason and the construct's location (LOWERING.md §0).
namespace std {
template <class P = void> struct coroutine_handle {
  static coroutine_handle from_address(void *) noexcept;
  template <class O> coroutine_handle(coroutine_handle<O>) noexcept;
  coroutine_handle() noexcept;
  void *address() const noexcept;
};
template <class R, class... A> struct coroutine_traits { using promise_type = typename R::promise_type; };
struct suspend_always { bool await_ready() const noexcept { return false; } void await_suspend(coroutine_handle<>) const noexcept {} void await_resume() const noexcept {} };
// CHECK-LABEL: root std::suspend_always::await_ready function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: ret [num]  ;{{.*}}
// CHECK-NEXT: goto -> B2
// CHECK-LABEL: root std::suspend_always::await_suspend function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(#param0)  ;{{.*}}
// CHECK-NEXT: decl Local(#param0)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK-LABEL: root std::suspend_always::await_resume function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
} // namespace std
struct D { D(); D(int); D(const D &); ~D(); int v; };
struct T { int v; };
struct E { E(); E(const E &); ~E(); int v; };
int g(); int h(int); void use(int); void usep(int *); void take(D); void taket(T);

// O1: a conversion function called by an explicit cast is the written call
// (`direct`), to a class with a destructor as to a trivial one.
struct S1 { operator D() const; operator T() const; };
void fO1a(S1 s) { take(static_cast<D>(s)); take(D(s)); take((D)s); }
// CHECK-LABEL: root fO1a function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(s) s  ;{{.*}}
// CHECK-NEXT: decl Local(s)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: call direct S1::operator D [Local(s)] -> Temporary#1(CXXStaticCastExpr) throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B12
// CHECK:  B2
// CHECK-NEXT: decl Temporary#1(CXXStaticCastExpr)  ;{{.*}}
// CHECK-NEXT: call direct take [obj Temporary#1(CXXStaticCastExpr)] throws  ;{{.*}}
// CHECK-NEXT: goto -> B3 !B10
// CHECK:  B3
// CHECK-NEXT: ends [Temporary#1(CXXStaticCastExpr) D::~D]  ;{{.*}}
// CHECK-NEXT: call direct S1::operator D [Local(s)] -> Temporary#2(CXXFunctionalCastExpr) throws  ;{{.*}}
// CHECK-NEXT: goto -> B4 !B12
// CHECK:  B4
// CHECK-NEXT: decl Temporary#2(CXXFunctionalCastExpr)  ;{{.*}}
// CHECK-NEXT: call direct take [obj Temporary#2(CXXFunctionalCastExpr)] throws  ;{{.*}}
// CHECK-NEXT: goto -> B5 !B9
// CHECK:  B5
// CHECK-NEXT: ends [Temporary#2(CXXFunctionalCastExpr) D::~D]  ;{{.*}}
// CHECK-NEXT: call direct S1::operator D [Local(s)] -> Temporary#3(CStyleCastExpr) throws  ;{{.*}}
// CHECK-NEXT: goto -> B6 !B12
// CHECK:  B6
// CHECK-NEXT: decl Temporary#3(CStyleCastExpr)  ;{{.*}}
// CHECK-NEXT: call direct take [obj Temporary#3(CStyleCastExpr)] throws  ;{{.*}}
// CHECK-NEXT: goto -> B7 !B8
// CHECK:  B7
// CHECK-NEXT: ends [Temporary#3(CStyleCastExpr) D::~D]  ;{{.*}}
// CHECK-NEXT: goto -> B11
// CHECK:  B8
// CHECK-NEXT: unwound [Temporary#3(CStyleCastExpr)]  ;{{.*}}
// CHECK-NEXT: goto -> B12
// CHECK:  B9
// CHECK-NEXT: unwound [Temporary#2(CXXFunctionalCastExpr)]  ;{{.*}}
// CHECK-NEXT: goto -> B12
// CHECK:  B10
// CHECK-NEXT: unwound [Temporary#1(CXXStaticCastExpr)]  ;{{.*}}
// CHECK-NEXT: goto -> B12
void fO1b(S1 s) { taket(static_cast<T>(s)); }
// CHECK-LABEL: root fO1b function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(s) s  ;{{.*}}
// CHECK-NEXT: decl Local(s)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: call direct S1::operator T [Local(s)] -> Temporary#1(CXXStaticCastExpr) throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B6
// CHECK:  B2
// CHECK-NEXT: decl Temporary#1(CXXStaticCastExpr)  ;{{.*}}
// CHECK-NEXT: call direct taket [obj Temporary#1(CXXStaticCastExpr)] throws  ;{{.*}}
// CHECK-NEXT: goto -> B3 !B4
// CHECK:  B3
// CHECK-NEXT: ends [Temporary#1(CXXStaticCastExpr)]  ;{{.*}}
// CHECK-NEXT: goto -> B5
// CHECK:  B4
// CHECK-NEXT: unwound [Temporary#1(CXXStaticCastExpr)]  ;{{.*}}
// CHECK-NEXT: goto -> B6

// O2: the written operand of `co_yield` when `yield_value` has a defaulted
// trailing parameter: `h` is `direct`, as with `await_transform`.
struct Loc { static Loc current() noexcept; };
struct Gen {
  struct promise_type {
    promise_type(); ~promise_type();
    Gen get_return_object();
    std::suspend_always initial_suspend() noexcept;
    std::suspend_always final_suspend() noexcept;
    void unhandled_exception();
    void return_void();
    std::suspend_always yield_value(int v, Loc l = Loc::current());
  };
};
Gen fO2() { co_yield h(1); }
// CHECK-LABEL: root fO2 function
// CHECK-NEXT: context 1 coroutine-part in 0
// CHECK-NEXT: context 2 coroutine-part in 0
// CHECK-NEXT: context 3 coroutine-part in 0
// CHECK-NEXT: context 4 coroutine-part in 0
// CHECK-NEXT: context 5 root in 0
// CHECK-NEXT: context 6 default-argument in 5
// CHECK-NEXT: context 7 coroutine-part in 5
// CHECK-NEXT: context 8 coroutine-part in 0
// CHECK-NEXT: context 9 coroutine-part in 0
// CHECK-NEXT: context 10 coroutine-part in 0
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = call direct __builtin_coro_size  ;{{.*}} ctx 1
// CHECK-NEXT: %2 = call direct operator new [%1] throws  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B2 !B28
// CHECK:  B2
// CHECK-NEXT: construct Local(__promise) Gen::promise_type::promise_type throws  ;{{.*}} ctx 2
// CHECK-NEXT: goto -> B3 !B28
// CHECK:  B3
// CHECK-NEXT: decl frame Local(__promise)  ;{{.*}} ctx 2
// CHECK-NEXT: goto -> B4
// CHECK:  B4
// CHECK-NEXT: call direct Gen::promise_type::get_return_object [Local(__promise)] -> ReturnSlot throws  ;{{.*}} ctx 3
// CHECK-NEXT: goto -> B5 !B26
// CHECK:  B5
// CHECK-NEXT: rampret [obj ReturnSlot]  ;{{.*}} ctx 3
// CHECK-NEXT: goto -> B6
// CHECK:  B6
// CHECK-NEXT: call direct Gen::promise_type::initial_suspend [Local(__promise)] -> Temporary#1(MaterializeTemporaryExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: decl Temporary#1(MaterializeTemporaryExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: %3 = call direct std::suspend_always::await_ready [Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}} ctx 4
// CHECK-NEXT: branch %3 -> B8 B7
// CHECK:  B7
// CHECK-NEXT: %4 = call direct __builtin_coro_frame  ;{{.*}} ctx 4
// CHECK-NEXT: call direct std::coroutine_handle<Gen::promise_type>::from_address [%4] -> Temporary#2(CallExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: decl Temporary#2(CallExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: construct Temporary#3(ImplicitCastExpr) std::coroutine_handle<>::coroutine_handle [obj Temporary#2(CallExpr)]  ;{{.*}} ctx 4
// CHECK-NEXT: decl Temporary#3(ImplicitCastExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: call direct std::suspend_always::await_suspend [Temporary#1(MaterializeTemporaryExpr), obj Temporary#3(ImplicitCastExpr)]  ;{{.*}} ctx 4
// CHECK-NEXT: suspend initial  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B8 ~B23
// CHECK:  B8
// CHECK-NEXT: call direct std::suspend_always::await_resume [Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}} ctx 4
// CHECK-NEXT: ends [Temporary#1(MaterializeTemporaryExpr), maybe Temporary#2(CallExpr), maybe Temporary#3(ImplicitCastExpr)]  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B9
// CHECK:  B9
// CHECK-NEXT: %5 = call direct h [num] throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B10 !B18
// CHECK:  B10
// CHECK-NEXT: default Temporary#4(CXXDefaultArgExpr) l  ;{{.*}} ctx 6
// CHECK-NEXT: decl Temporary#4(CXXDefaultArgExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: call direct Gen::promise_type::yield_value [Local(__promise), %5, obj Temporary#4(CXXDefaultArgExpr)] -> Temporary#5(MaterializeTemporaryExpr) throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B11 !B17
// CHECK:  B11
// CHECK-NEXT: decl Temporary#5(MaterializeTemporaryExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: %6 = call direct std::suspend_always::await_ready [Temporary#5(MaterializeTemporaryExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: branch %6 -> B13 B12
// CHECK:  B12
// CHECK-NEXT: %7 = call direct __builtin_coro_frame  ;{{.*}} ctx 5
// CHECK-NEXT: call direct std::coroutine_handle<Gen::promise_type>::from_address [%7] -> Temporary#6(CallExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: decl Temporary#6(CallExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: construct Temporary#7(ImplicitCastExpr) std::coroutine_handle<>::coroutine_handle [obj Temporary#6(CallExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: decl Temporary#7(ImplicitCastExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: call direct std::suspend_always::await_suspend [Temporary#5(MaterializeTemporaryExpr), obj Temporary#7(ImplicitCastExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: suspend yield  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B13 ~B16
// CHECK:  B13
// CHECK-NEXT: call direct std::suspend_always::await_resume [Temporary#5(MaterializeTemporaryExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: ends [Temporary#4(CXXDefaultArgExpr), Temporary#5(MaterializeTemporaryExpr), maybe Temporary#6(CallExpr), maybe Temporary#7(ImplicitCastExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B14
// CHECK:  B14
// CHECK-NEXT: call direct Gen::promise_type::return_void [Local(__promise)] coreturn throws  ;{{.*}} ctx 7
// CHECK-NEXT: goto -> B15 !B18
// CHECK:  B15
// CHECK-NEXT: coret  ;{{.*}} ctx 7
// CHECK-NEXT: goto -> B19
// CHECK:  B16
// CHECK-NEXT: ends destroying [Temporary#4(CXXDefaultArgExpr), Temporary#5(MaterializeTemporaryExpr), Temporary#6(CallExpr), Temporary#7(ImplicitCastExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B24
// CHECK:  B17
// CHECK-NEXT: unwound [Temporary#4(CXXDefaultArgExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B18
// CHECK:  B18
// CHECK-NEXT: call direct Gen::promise_type::unhandled_exception [Local(__promise)] throws  ;{{.*}} ctx 8
// CHECK-NEXT: goto -> B19 !B28
// CHECK:  B19
// CHECK-NEXT: call direct Gen::promise_type::final_suspend [Local(__promise)] -> Temporary#8(MaterializeTemporaryExpr)  ;{{.*}} ctx 9
// CHECK-NEXT: decl Temporary#8(MaterializeTemporaryExpr)  ;{{.*}} ctx 9
// CHECK-NEXT: %8 = call direct std::suspend_always::await_ready [Temporary#8(MaterializeTemporaryExpr)]  ;{{.*}} ctx 9
// CHECK-NEXT: branch %8 -> B21 B20
// CHECK:  B20
// CHECK-NEXT: %9 = call direct __builtin_coro_frame  ;{{.*}} ctx 9
// CHECK-NEXT: call direct std::coroutine_handle<Gen::promise_type>::from_address [%9] -> Temporary#9(CallExpr)  ;{{.*}} ctx 9
// CHECK-NEXT: decl Temporary#9(CallExpr)  ;{{.*}} ctx 9
// CHECK-NEXT: construct Temporary#10(ImplicitCastExpr) std::coroutine_handle<>::coroutine_handle [obj Temporary#9(CallExpr)]  ;{{.*}} ctx 9
// CHECK-NEXT: decl Temporary#10(ImplicitCastExpr)  ;{{.*}} ctx 9
// CHECK-NEXT: call direct std::suspend_always::await_suspend [Temporary#8(MaterializeTemporaryExpr), obj Temporary#10(ImplicitCastExpr)]  ;{{.*}} ctx 9
// CHECK-NEXT: suspend final  ;{{.*}} ctx 9
// CHECK-NEXT: goto -> B21 ~B22
// CHECK:  B21
// CHECK-NEXT: call direct std::suspend_always::await_resume [Temporary#8(MaterializeTemporaryExpr)]  ;{{.*}} ctx 9
// CHECK-NEXT: ends [Temporary#8(MaterializeTemporaryExpr), maybe Temporary#10(ImplicitCastExpr), maybe Temporary#9(CallExpr)]  ;{{.*}} ctx 9
// CHECK-NEXT: goto -> B24
// CHECK:  B22
// CHECK-NEXT: ends destroying [Temporary#10(ImplicitCastExpr), Temporary#8(MaterializeTemporaryExpr), Temporary#9(CallExpr)]  ;{{.*}} ctx 9
// CHECK-NEXT: goto -> B24
// CHECK:  B23
// CHECK-NEXT: ends destroying [Temporary#1(MaterializeTemporaryExpr), Temporary#2(CallExpr), Temporary#3(ImplicitCastExpr)]  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B24
// CHECK:  B24
// CHECK-NEXT: ends [Local(__promise) Gen::promise_type::~promise_type]  ;{{.*}}
// CHECK-NEXT: goto -> B25
// CHECK:  B25
// CHECK-NEXT: %10 = call direct __builtin_coro_frame  ;{{.*}} ctx 10
// CHECK-NEXT: %11 = call direct __builtin_coro_free [%10]  ;{{.*}} ctx 10
// CHECK-NEXT: %12 = call direct __builtin_coro_size  ;{{.*}} ctx 10
// CHECK-NEXT: call direct operator delete [%11, %12]  ;{{.*}} ctx 10
// CHECK-NEXT: goto -> B27
// CHECK:  B26
// CHECK-NEXT: unwound [Local(__promise)]  ;{{.*}} ctx 3
// CHECK-NEXT: goto -> B28
// CHECK-LABEL: root Gen::promise_type::yield_value(l) default-argument
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: call direct Loc::current -> ReturnSlot  ;{{.*}}
// CHECK-NEXT: goto -> B2
// CHECK:  B2
// CHECK-NEXT: ret [obj ReturnSlot]  ;{{.*}}
// CHECK-NEXT: goto -> B3

// O3: an immediate invocation is its value; nothing below it runs (no call,
// no address of `a` given away). A `constexpr` variable stores its value.
template <class Element, unsigned long t_Size> consteval unsigned long fg_ArraySize(Element (&)[t_Size]) noexcept { return t_Size; }
struct L { static consteval L current() noexcept { return L{3}; } int x; };
// CHECK-LABEL: root L::L function
// CHECK:  B0 entry
// CHECK-NEXT: param ParamReferent(#param0)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load ParamReferent(#param0).Field(x)  ;{{.*}}
// CHECK-NEXT: store init This.Field(x) [%1]  ;{{.*}}
// CHECK-NEXT: initdone This.Field(x)  ;{{.*}}
// CHECK-NEXT: goto -> B2
void usel(L);
void fO3a() { int a[4]; use(fg_ArraySize(a)); }
// CHECK-LABEL: root fO3a function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: decl Local(a)  ;{{.*}}
// CHECK-NEXT: %1 = compute [num]  ;{{.*}}
// CHECK-NEXT: call direct use [%1] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B3
// CHECK:  B2
// CHECK-NEXT: ends [Local(a)]  ;{{.*}}
// CHECK-NEXT: goto -> B4
// CHECK:  B3
// CHECK-NEXT: unwound [Local(a)]  ;{{.*}}
// CHECK-NEXT: goto -> B5
void fO3b() { usel(L::current()); }
// CHECK-LABEL: root fO3b function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: store init Temporary#1(ConstantExpr).Field(x) [num]  ;{{.*}}
// CHECK-NEXT: decl Temporary#1(ConstantExpr)  ;{{.*}}
// CHECK-NEXT: call direct usel [obj Temporary#1(ConstantExpr)] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B3
// CHECK:  B2
// CHECK-NEXT: ends [Temporary#1(ConstantExpr)]  ;{{.*}}
// CHECK-NEXT: goto -> B4
// CHECK:  B3
// CHECK-NEXT: unwound [Temporary#1(ConstantExpr)]  ;{{.*}}
// CHECK-NEXT: goto -> B5
void fO3c() { constexpr L l = L::current(); usel(l); }
// CHECK-LABEL: root fO3c function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: store init Local(l).Field(x) [num]  ;{{.*}}
// CHECK-NEXT: decl Local(l)  ;{{.*}}
// CHECK-NEXT: construct Temporary#1(CXXConstructExpr) L::L [&Local(l)]  ;{{.*}}
// CHECK-NEXT: decl Temporary#1(CXXConstructExpr)  ;{{.*}}
// CHECK-NEXT: call direct usel [obj Temporary#1(CXXConstructExpr)] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B3
// CHECK:  B2
// CHECK-NEXT: ends [Temporary#1(CXXConstructExpr)]  ;{{.*}}
// CHECK-NEXT: ends [Local(l)]  ;{{.*}}
// CHECK-NEXT: goto -> B4
// CHECK:  B3
// CHECK-NEXT: unwound [Local(l), Temporary#1(CXXConstructExpr)]  ;{{.*}}
// CHECK-NEXT: goto -> B5
constexpr int gc_Size = 4 * 2;
// CHECK-LABEL: root gc_Size initializer
// CHECK:  B0 entry
// CHECK-NEXT: store init Global(gc_Size) [num]  ;{{.*}}
// CHECK-NEXT: goto -> B1
constexpr const int *gc_pSize = &gc_Size;
// CHECK-LABEL: root gc_pSize initializer
// CHECK:  B0 entry
// CHECK-NEXT: store init Global(gc_pSize) [&Global(gc_Size)]  ;{{.*}}
// CHECK-NEXT: goto -> B1

// O4: `virtual` only where the dynamic class isn't known: `This` in a
// constructor or a destructor, a final class, a complete object are `direct`
// (of the known class's overrider); through a pointer or a reference they
// are `virtual`.
struct B { virtual int vf(); virtual ~B(); B(); };
struct F final : B { F(); };
// CHECK-LABEL: root F::~F function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: ends [This.Base(B) B::~B]  ;{{.*}}
// CHECK-NEXT: goto -> B2
struct C : B { C() { vf(); } ~C() { vf(); } int vf() override; int k() { return vf(); } };
// CHECK-LABEL: root C::C function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: construct This.Base(B) B::B throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B4
// CHECK:  B2
// CHECK-NEXT: initdone This.Base(B)  ;{{.*}}
// CHECK-NEXT: %1 = call direct C::vf [This] throws  ;{{.*}}
// CHECK-NEXT: goto -> B3 !B4
// CHECK-LABEL: root C::~C function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = call direct C::vf [This] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B3
// CHECK:  B2
// CHECK-NEXT: ends [This.Base(B) B::~B]  ;{{.*}}
// CHECK-NEXT: goto -> B4
// CHECK:  B3
// CHECK-NEXT: terminate
// CHECK-LABEL: root C::k function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = call virtual C::vf [This] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B4
// CHECK:  B2
// CHECK-NEXT: ret [%1]  ;{{.*}}
// CHECK-NEXT: goto -> B3
struct G : B { G() { static_cast<B *>(this)->vf(); } int vf() override; };
// CHECK-LABEL: root G::G function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: construct This.Base(B) B::B throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B4
// CHECK:  B2
// CHECK-NEXT: initdone This.Base(B)  ;{{.*}}
// CHECK-NEXT: %1 = call direct G::vf [This.Base(B)] throws  ;{{.*}}
// CHECK-NEXT: goto -> B3 !B4
// CHECK-LABEL: root G::~G function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: ends [This.Base(B) B::~B]  ;{{.*}}
// CHECK-NEXT: goto -> B2
void fO4a(F *p, F &r, F f) { p->vf(); r.vf(); f.vf(); }
// CHECK-LABEL: root fO4a function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(p) p  ;{{.*}}
// CHECK-NEXT: decl Local(p)  ;{{.*}}
// CHECK-NEXT: param ParamReferent(r) r  ;{{.*}}
// CHECK-NEXT: param Local(f) f  ;{{.*}}
// CHECK-NEXT: decl Local(f)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(p)  ;{{.*}}
// CHECK-NEXT: %2 = ptr base B [%1]  ;{{.*}}
// CHECK-NEXT: %3 = deref %2  ;{{.*}}
// CHECK-NEXT: %4 = call direct B::vf [%3] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B5
// CHECK:  B2
// CHECK-NEXT: %5 = call direct B::vf [ParamReferent(r).Base(B)] throws  ;{{.*}}
// CHECK-NEXT: goto -> B3 !B5
// CHECK:  B3
// CHECK-NEXT: %6 = call direct B::vf [Local(f).Base(B)] throws  ;{{.*}}
// CHECK-NEXT: goto -> B4 !B5
void fO4b(B *p) { B b; b.vf(); G g; static_cast<B &>(g).vf(); p->vf(); }
// CHECK-LABEL: root fO4b function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(p) p  ;{{.*}}
// CHECK-NEXT: decl Local(p)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: construct Local(b) B::B throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B12
// CHECK:  B2
// CHECK-NEXT: decl Local(b)  ;{{.*}}
// CHECK-NEXT: %1 = call direct B::vf [Local(b)] throws  ;{{.*}}
// CHECK-NEXT: goto -> B3 !B10
// CHECK:  B3
// CHECK-NEXT: construct Local(g) G::G throws  ;{{.*}}
// CHECK-NEXT: goto -> B4 !B9
// CHECK:  B4
// CHECK-NEXT: decl Local(g)  ;{{.*}}
// CHECK-NEXT: %2 = call direct G::vf [Local(g).Base(B)] throws  ;{{.*}}
// CHECK-NEXT: goto -> B5 !B8
// CHECK:  B5
// CHECK-NEXT: %3 = load Local(p)  ;{{.*}}
// CHECK-NEXT: %4 = deref %3  ;{{.*}}
// CHECK-NEXT: %5 = call virtual B::vf [%4] throws  ;{{.*}}
// CHECK-NEXT: goto -> B6 !B7
// CHECK:  B6
// CHECK-NEXT: ends [Local(b) B::~B, Local(g) G::~G]  ;{{.*}}
// CHECK-NEXT: goto -> B11
// CHECK:  B7
// CHECK-NEXT: unwound [Local(b), Local(g)]  ;{{.*}}
// CHECK-NEXT: goto -> B12
// CHECK:  B8
// CHECK-NEXT: unwound [Local(b), Local(g)]  ;{{.*}}
// CHECK-NEXT: goto -> B12
// CHECK:  B9
// CHECK-NEXT: unwound [Local(b)]  ;{{.*}}
// CHECK-NEXT: goto -> B12
// CHECK:  B10
// CHECK-NEXT: unwound [Local(b)]  ;{{.*}}
// CHECK-NEXT: goto -> B12

// O7 and D10: `delete` calls the destructor the way `p->~D()` does, of a
// polymorphic class or not, then `endlife`, then `operator delete`.
void fO7a(B *p) { delete p; }
// CHECK-LABEL: root fO7a function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(p) p  ;{{.*}}
// CHECK-NEXT: decl Local(p)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(p)  ;{{.*}}
// CHECK-NEXT: %2 = deref %1  ;{{.*}}
// CHECK-NEXT: call virtual B::~B [%2] implicit  ;{{.*}}
// CHECK-NEXT: %3 = deref %1  ;{{.*}}
// CHECK-NEXT: endlife %3  ;{{.*}}
// CHECK-NEXT: unknown CXXDeleteExpr [%1]  ;{{.*}}
// CHECK-NEXT: goto -> B2
void fO7b(F *p) { delete p; }
// CHECK-LABEL: root fO7b function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(p) p  ;{{.*}}
// CHECK-NEXT: decl Local(p)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(p)  ;{{.*}}
// CHECK-NEXT: %2 = deref %1  ;{{.*}}
// CHECK-NEXT: call direct F::~F [%2] implicit  ;{{.*}}
// CHECK-NEXT: %3 = deref %1  ;{{.*}}
// CHECK-NEXT: endlife %3  ;{{.*}}
// CHECK-NEXT: unknown CXXDeleteExpr [%1]  ;{{.*}}
// CHECK-NEXT: goto -> B2
void fO7c(D *p) { delete p; }
// CHECK-LABEL: root fO7c function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(p) p  ;{{.*}}
// CHECK-NEXT: decl Local(p)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(p)  ;{{.*}}
// CHECK-NEXT: %2 = deref %1  ;{{.*}}
// CHECK-NEXT: call direct D::~D [%2] implicit  ;{{.*}}
// CHECK-NEXT: %3 = deref %1  ;{{.*}}
// CHECK-NEXT: endlife %3  ;{{.*}}
// CHECK-NEXT: call direct operator delete [%1, num] implicit  ;{{.*}}
// CHECK-NEXT: goto -> B2

// O6: atomic builtins are `unknown` over their operands, written as an
// AtomicExpr; one written as a call that the builtin table doesn't list is a
// call by its declaration (Assignment 35, design (a)).
void fO6(_Atomic int *p, int *r) { use(__c11_atomic_fetch_add(p, 1, 5)); use(__atomic_load_n(r, 5)); __c11_atomic_store(p, 3, 0); use(__sync_fetch_and_add(r, 4)); }
// CHECK-LABEL: root fO6 function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(p) p  ;{{.*}}
// CHECK-NEXT: decl Local(p)  ;{{.*}}
// CHECK-NEXT: param Local(r) r  ;{{.*}}
// CHECK-NEXT: decl Local(r)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(p)  ;{{.*}}
// CHECK-NEXT: %2 = unknown AtomicExpr [%1, num, num]  ;{{.*}}
// CHECK-NEXT: call direct use [%2] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B5
// CHECK:  B2
// CHECK-NEXT: %3 = load Local(r)  ;{{.*}}
// CHECK-NEXT: %4 = unknown AtomicExpr [%3, num]  ;{{.*}}
// CHECK-NEXT: call direct use [%4] throws  ;{{.*}}
// CHECK-NEXT: goto -> B3 !B5
// CHECK:  B3
// CHECK-NEXT: %5 = load Local(p)  ;{{.*}}
// CHECK-NEXT: unknown AtomicExpr [%5, num, num]  ;{{.*}}
// CHECK-NEXT: %6 = load Local(r)  ;{{.*}}
// CHECK-NEXT: %7 = call direct __sync_fetch_and_add_4 [%6, num]  ;{{.*}}
// CHECK-NEXT: call direct use [%7] throws  ;{{.*}}
// CHECK-NEXT: goto -> B4 !B5

// L1: a function-try-block of a constructor or a destructor is refused.
struct CL1 { ~CL1() try { use(1); } catch (E &e) { if (g()) return; use(2); } };
// CHECK-LABEL: root CL1::~CL1 refused: a function-try-block of a constructor or a destructor
// CHECK-SAME: {{^}} @[[@LINE-2]]:21
struct CL1b { D m; CL1b() try : m(D(1).v) { use(1); } catch (...) { use(2); } };
// CHECK-LABEL: root CL1b::CL1b refused: a function-try-block of a constructor or a destructor
// CHECK-SAME: {{^}} @[[@LINE-2]]:27
void fL1(int x) try { use(x); } catch (E &e) { use(e.v); }
// CHECK-LABEL: root fL1 function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(x) x  ;{{.*}}
// CHECK-NEXT: decl Local(x)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(x)  ;{{.*}}
// CHECK-NEXT: call direct use [%1] throws  ;{{.*}}
// CHECK-NEXT: goto -> B6 !B2
// CHECK:  B2
// CHECK-NEXT: dispatch -> B3 !B7
// CHECK:  B3
// CHECK-NEXT: catchparam Local(e)  ;{{.*}}
// CHECK-NEXT: decl Local(e)  ;{{.*}}
// CHECK-NEXT: %2 = load Local(e)  ;{{.*}}
// CHECK-NEXT: %3 = deref %2  ;{{.*}}
// CHECK-NEXT: %4 = field %3 v  ;{{.*}}
// CHECK-NEXT: %5 = load %4  ;{{.*}}
// CHECK-NEXT: call direct use [%5] throws  ;{{.*}}
// CHECK-NEXT: goto -> B4 !B5
// CHECK:  B4
// CHECK-NEXT: ends [Local(e)]  ;{{.*}}
// CHECK-NEXT: goto -> B6
// CHECK:  B5
// CHECK-NEXT: unwound [Local(e)]  ;{{.*}}
// CHECK-NEXT: goto -> B7

// L2: a jump out of a statement expression is refused, and so is a `break`
// out of one; a jump inside one is not.
void fL2a() { use(D(1).v + ({ D t2; if (g()) goto out2; 3; })); out2: ; }
// CHECK-LABEL: root fL2a refused: a jump out of or into a statement expression
// CHECK-SAME: {{^}} @[[@LINE-2]]:46
void fL2b() { for (;;) use(({ if (g()) break; 1; })); }
// CHECK-LABEL: root fL2b refused: a jump out of or into a statement expression
// CHECK-SAME: {{^}} @[[@LINE-2]]:40
void fL2c() { use(({ int k = 0; again: if (g()) { ++k; goto again; } k; })); }
// CHECK-LABEL: root fL2c function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: store init Local(k) [num]  ;{{.*}}
// CHECK-NEXT: decl Local(k)  ;{{.*}}
// CHECK-NEXT: goto -> B2
// CHECK:  B2
// CHECK-NEXT: %1 = call direct g throws  ;{{.*}}
// CHECK-NEXT: goto -> B3 !B6
// CHECK:  B3
// CHECK-NEXT: %2 = compute [%1]  ;{{.*}}
// CHECK-NEXT: branch %2 -> B4 B5
// CHECK:  B4
// CHECK-NEXT: %4 = load Local(k)  ;{{.*}}
// CHECK-NEXT: %5 = compute [%4]  ;{{.*}}
// CHECK-NEXT: store assign Local(k) [%5]  ;{{.*}}
// CHECK-NEXT: goto -> B2
// CHECK:  B5
// CHECK-NEXT: %3 = load Local(k)  ;{{.*}}
// CHECK-NEXT: ends [Local(k)]  ;{{.*}}
// CHECK-NEXT: call direct use [%3] throws  ;{{.*}}
// CHECK-NEXT: goto -> B7 !B8
// CHECK:  B6
// CHECK-NEXT: unwound [Local(k)]  ;{{.*}}
// CHECK-NEXT: goto -> B8

// L3: an indirect goto and the address of a label are refused.
void fL3(int k) { static void *t[] = {&&a, &&b}; { int x = g(); use(x); goto *t[k]; } a: use(1); b: use(2); }
// CHECK-LABEL: root fL3 refused: the address of a label
// CHECK-SAME: {{^}} @[[@LINE-2]]:39

// O5: a designated initializer of an array element is refused; of a member,
// it is not.
struct P { int x, y, z; };
void fO5a(int k) { int *a[4] = {[0] = &k, [3] = &k}; usep(a[1]); }
// CHECK-LABEL: root fO5a refused: a designated initializer of an array element
// CHECK-SAME: {{^}} @[[@LINE-2]]:33
void fO5b() { P p = {.z = 1}; use(p.y); }
// CHECK-LABEL: root fO5b function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: store init Local(p).Field(x) [num]  ;{{.*}}
// CHECK-NEXT: store init Local(p).Field(y) [num]  ;{{.*}}
// CHECK-NEXT: store init Local(p).Field(z) [num]  ;{{.*}}
// CHECK-NEXT: decl Local(p)  ;{{.*}}
// CHECK-NEXT: %1 = load Local(p).Field(y)  ;{{.*}}
// CHECK-NEXT: call direct use [%1] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B3
// CHECK:  B2
// CHECK-NEXT: ends [Local(p)]  ;{{.*}}
// CHECK-NEXT: goto -> B4
// CHECK:  B3
// CHECK-NEXT: unwound [Local(p)]  ;{{.*}}
// CHECK-NEXT: goto -> B5

// A use of a default that has a refused construct refuses the root that
// uses it (the use applies the default's root), at the construct itself.
struct WD { int a[2] = {[1] = 3}; };
void fWD() { WD w{}; use(w.a[0]); }
// CHECK-LABEL: root fWD refused: a designated initializer of an array element
// CHECK-SAME: {{^}} @[[@LINE-3]]:25

// O3: an immediate invocation of a constructor initializes the argument by
// its value, which of an empty class stores nothing (and no constructor
// runs).
struct CZero { consteval CZero(int _Zero) { if (_Zero != 0) use(1); } };
void takez(CZero);
void fZero() { takez(0); }
// CHECK-LABEL: root fZero function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: decl Temporary#1(ImplicitCastExpr)  ;{{.*}}
// CHECK-NEXT: call direct takez [obj Temporary#1(ImplicitCastExpr)] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B3
// CHECK:  B2
// CHECK-NEXT: ends [Temporary#1(ImplicitCastExpr)]  ;{{.*}}
// CHECK-NEXT: goto -> B4
// CHECK:  B3
// CHECK-NEXT: unwound [Temporary#1(ImplicitCastExpr)]  ;{{.*}}
// CHECK-NEXT: goto -> B5

// Found in Assignment 11 (the fourth review of the solver's U4 shape, in the
// verifier): a jump out of a `try` ends what was made in it while in it, so
// an exception from its destructor goes to the handler with what was made
// outside still alive; what was made outside ends after, its exception going
// where its own making's would (one `ends` per set of `try` blocks).
struct CThrowingEnd { ~CThrowingEnd() noexcept(false); };
// CHECK-LABEL: root CThrowingEnd::CThrowingEnd function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
void fEndsLeaveTry(int *_p) {
// CHECK-LABEL: root fEndsLeaveTry function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(_p) _p  ;{{.*}}
// CHECK-NEXT: decl Local(_p)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: construct Local(o) CThrowingEnd::CThrowingEnd  ;{{.*}}
// CHECK-NEXT: decl Local(o)  ;{{.*}}
// CHECK-NEXT: %1 = load Local(_p)  ;{{.*}}
// CHECK-NEXT: store init Local(x) [%1]  ;{{.*}}
// CHECK-NEXT: decl Local(x)  ;{{.*}}
// CHECK-NEXT: construct Local(d) CThrowingEnd::CThrowingEnd  ;{{.*}}
// CHECK-NEXT: decl Local(d)  ;{{.*}}
// CHECK-NEXT: %2 = load Local(_p)  ;{{.*}}
// CHECK-NEXT: %3 = compute truth [%2]  ;{{.*}}
// CHECK-NEXT: branch %3 -> B2 B6
// CHECK:  B2
// CHECK-NEXT: ret  ;{{.*}}
// CHECK-NEXT: ends [Local(d) CThrowingEnd::~CThrowingEnd] throws  ;{{.*}}
// CHECK-NEXT: goto -> B3 !B5
// CHECK:  B3
// CHECK-NEXT: ends [Local(o) CThrowingEnd::~CThrowingEnd, Local(x)] throws  ;{{.*}}
// CHECK-NEXT: goto -> B13 !B4
// CHECK:  B4
// CHECK-NEXT: unwound [Local(o), Local(x)]  ;{{.*}}
// CHECK-NEXT: goto -> B14
// CHECK:  B5
// CHECK-NEXT: unwound [Local(d)]  ;{{.*}}
// CHECK-NEXT: goto -> B8
// CHECK:  B6
// CHECK-NEXT: ends [Local(d) CThrowingEnd::~CThrowingEnd] throws  ;{{.*}}
// CHECK-NEXT: goto -> B10 !B7
// CHECK:  B7
// CHECK-NEXT: unwound [Local(d)]  ;{{.*}}
// CHECK-NEXT: goto -> B8
// CHECK:  B8
// CHECK-NEXT: dispatch -> B9
// CHECK:  B9
// CHECK-NEXT: %4 = load Local(x)  ;{{.*}}
// CHECK-NEXT: call direct usep [%4] throws  ;{{.*}}
// CHECK-NEXT: goto -> B10 !B12
// CHECK:  B10
// CHECK-NEXT: ends [Local(o) CThrowingEnd::~CThrowingEnd, Local(x)] throws  ;{{.*}}
// CHECK-NEXT: goto -> B13 !B11
// CHECK:  B11
// CHECK-NEXT: unwound [Local(o), Local(x)]  ;{{.*}}
// CHECK-NEXT: goto -> B14
// CHECK:  B12
// CHECK-NEXT: unwound [Local(o), Local(x)]  ;{{.*}}
// CHECK-NEXT: goto -> B14
  CThrowingEnd o;
  int *x = _p;
  try {
    CThrowingEnd d;
    if (_p)
      return;
  } catch (...) {
    usep(x);
  }
}

