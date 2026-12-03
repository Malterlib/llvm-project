// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: dump}}" %s -- -std=c++2c -Wno-vla-cxx-extension -I %S/Inputs 2>/dev/null | FileCheck %s --enable-var-scope
// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: count}}" %s -- -std=c++2c -Wno-vla-cxx-extension -I %S/Inputs 2>/dev/null | FileCheck %s --check-prefix=COUNT
// COUNT-DAG: lowering-refused 1 an asm goto
// COUNT-DAG: lowering-refused 2 a designated initializer of an array element
// COUNT-DAG: lowering-not-roots {{[0-9]+}} an immediate function
// COUNT-NOT: lowering-verify {{[0-9]+}}
// COUNT: lowering-verify-roots
// The sixth review of the lowering (#1 to #14), each case named by it.
// Refused roots are refused with their reason and location (LOWERING.md §0).
namespace std {
struct source_location {
// CHECK-LABEL: root std::source_location::source_location function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: store init This.Field(i) [null]  ;{{.*}}
// CHECK-NEXT: initdone This.Field(i)  ;{{.*}}
// CHECK-NEXT: goto -> B2
// CHECK-LABEL: root std::source_location::source_location function
// CHECK:  B0 entry
// CHECK-NEXT: param ParamReferent(#param0)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load ParamReferent(#param0).Field(i)  ;{{.*}}
// CHECK-NEXT: store init This.Field(i) [%1]  ;{{.*}}
// CHECK-NEXT: initdone This.Field(i)  ;{{.*}}
// CHECK-NEXT: goto -> B2
  struct __impl { const char *_M_file_name; const char *_M_function_name; unsigned _M_line, _M_column; };
  static consteval source_location current(const __impl *p = __builtin_source_location()) noexcept { source_location s; s.i = p; return s; }
  const __impl *i = nullptr;
};
} // namespace std
struct Str { Str(); ~Str(); };
struct Z { int *p; Str s; };
// CHECK-LABEL: root Z::~Z function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: ends [This.Field(s) Str::~Str]  ;{{.*}}
// CHECK-NEXT: goto -> B2
// CHECK-LABEL: root Z::Z function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: construct This.Field(s) Str::Str throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B4
// CHECK:  B2
// CHECK-NEXT: initdone This.Field(s)  ;{{.*}}
// CHECK-NEXT: goto -> B3
struct Z2 { int *p; Str s; Z2() = default; };
// CHECK-LABEL: root Z2::Z2 function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: construct This.Field(s) Str::Str throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B4
// CHECK:  B2
// CHECK-NEXT: initdone This.Field(s)  ;{{.*}}
// CHECK-NEXT: goto -> B3
// CHECK-LABEL: root Z2::~Z2 function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: ends [This.Field(s) Str::~Str]  ;{{.*}}
// CHECK-NEXT: goto -> B2
struct Q { int *p; int n; };
int gi;
int g();
void use(int);
void usep(int *);

// #1: value-initialization of a class whose default constructor isn't
// user-provided zero-initializes it first, in every spelling.
void fV1() { Z z{}; usep(z.p); }
// CHECK-LABEL: root fV1 function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: store init Local(z).Field(p) [null]  ;{{.*}}
// CHECK-NEXT: construct Local(z).Field(s) Str::Str throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B6
// CHECK:  B2
// CHECK-NEXT: decl Local(z)  ;{{.*}}
// CHECK-NEXT: %1 = load Local(z).Field(p)  ;{{.*}}
// CHECK-NEXT: call direct usep [%1] throws  ;{{.*}}
// CHECK-NEXT: goto -> B3 !B4
// CHECK:  B3
// CHECK-NEXT: ends [Local(z) Z::~Z]  ;{{.*}}
// CHECK-NEXT: goto -> B5
// CHECK:  B4
// CHECK-NEXT: unwound [Local(z)]  ;{{.*}}
// CHECK-NEXT: goto -> B6
void fV2() { Z z = Z(); usep(z.p); }
// CHECK-LABEL: root fV2 function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: store init Local(z) [null]  ;{{.*}}
// CHECK-NEXT: construct Local(z) Z::Z throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B6
// CHECK:  B2
// CHECK-NEXT: decl Local(z)  ;{{.*}}
// CHECK-NEXT: %1 = load Local(z).Field(p)  ;{{.*}}
// CHECK-NEXT: call direct usep [%1] throws  ;{{.*}}
// CHECK-NEXT: goto -> B3 !B4
// CHECK:  B3
// CHECK-NEXT: ends [Local(z) Z::~Z]  ;{{.*}}
// CHECK-NEXT: goto -> B5
// CHECK:  B4
// CHECK-NEXT: unwound [Local(z)]  ;{{.*}}
// CHECK-NEXT: goto -> B6
void fV3() { Z2 z{}; usep(z.p); }
// CHECK-LABEL: root fV3 function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: store init Local(z) [null]  ;{{.*}}
// CHECK-NEXT: construct Local(z) Z2::Z2 throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B6
// CHECK:  B2
// CHECK-NEXT: decl Local(z)  ;{{.*}}
// CHECK-NEXT: %1 = load Local(z).Field(p)  ;{{.*}}
// CHECK-NEXT: call direct usep [%1] throws  ;{{.*}}
// CHECK-NEXT: goto -> B3 !B4
// CHECK:  B3
// CHECK-NEXT: ends [Local(z) Z2::~Z2]  ;{{.*}}
// CHECK-NEXT: goto -> B5
// CHECK:  B4
// CHECK-NEXT: unwound [Local(z)]  ;{{.*}}
// CHECK-NEXT: goto -> B6
void fV4() { usep(Q().p); }
// CHECK-LABEL: root fV4 function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: store init Temporary#1(MaterializeTemporaryExpr) [null]  ;{{.*}}
// CHECK-NEXT: construct Temporary#1(MaterializeTemporaryExpr) Q::Q  ;{{.*}}
// CHECK-NEXT: decl Temporary#1(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: %1 = load Temporary#1(MaterializeTemporaryExpr).Field(p)  ;{{.*}}
// CHECK-NEXT: call direct usep [%1] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B3
// CHECK:  B2
// CHECK-NEXT: ends [Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}}
// CHECK-NEXT: goto -> B4
// CHECK:  B3
// CHECK-NEXT: unwound [Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}}
// CHECK-NEXT: goto -> B5
void fV5() { Z *h = new Z(); usep(h->p); }
// CHECK-LABEL: root fV5 function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = call direct operator new [num] implicit throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B7
// CHECK:  B2
// CHECK-NEXT: store init Heap#1(CXXNewExpr) [null]  ;{{.*}}
// CHECK-NEXT: construct Heap#1(CXXNewExpr) Z::Z throws  ;{{.*}}
// CHECK-NEXT: goto -> B3 !B7
// CHECK:  B3
// CHECK-NEXT: store init Local(h) [&Heap#1(CXXNewExpr)]  ;{{.*}}
// CHECK-NEXT: decl Local(h)  ;{{.*}}
// CHECK-NEXT: %2 = load Local(h)  ;{{.*}}
// CHECK-NEXT: %3 = deref %2  ;{{.*}}
// CHECK-NEXT: %4 = field %3 p  ;{{.*}}
// CHECK-NEXT: %5 = load %4  ;{{.*}}
// CHECK-NEXT: call direct usep [%5] throws  ;{{.*}}
// CHECK-NEXT: goto -> B4 !B5
// CHECK:  B4
// CHECK-NEXT: ends [Local(h)]  ;{{.*}}
// CHECK-NEXT: goto -> B6
// CHECK:  B5
// CHECK-NEXT: unwound [Local(h)]  ;{{.*}}
// CHECK-NEXT: goto -> B7
struct HM { Q m; HM() : m() {} };
// CHECK-LABEL: root HM::HM function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: store init This.Field(m) [null]  ;{{.*}}
// CHECK-NEXT: construct This.Field(m) Q::Q  ;{{.*}}
// CHECK-NEXT: initdone This.Field(m)  ;{{.*}}
// CHECK-NEXT: goto -> B2

// #2: a constant of an enclosing function, read in a lambda that leaves or
// in a local class: its value, never another root's local.
int fK4() {
// CHECK-LABEL: root fK4 function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: store init Local(p) [&Global(gi)]  ;{{.*}}
// CHECK-NEXT: decl Local(p)  ;{{.*}}
// CHECK-NEXT: store init Local(n) [num]  ;{{.*}}
// CHECK-NEXT: decl Local(n)  ;{{.*}}
// CHECK-NEXT: store init Local(m) [num]  ;{{.*}}
// CHECK-NEXT: decl Local(m)  ;{{.*}}
// CHECK-NEXT: mkclosure leaves Local(f) <anonymous>  ;{{.*}}
// CHECK-NEXT: decl Local(f)  ;{{.*}}
// CHECK-NEXT: %1 = call direct fK4()::(lambda)::operator() [Local(f)] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B3
// CHECK:  B2
// CHECK-NEXT: ret [%1]  ;{{.*}}
// CHECK-NEXT: ends [Local(f), Local(m), Local(n), Local(p)]  ;{{.*}}
// CHECK-NEXT: goto -> B4
// CHECK:  B3
// CHECK-NEXT: unwound [Local(f), Local(m), Local(n), Local(p)]  ;{{.*}}
// CHECK-NEXT: goto -> B5
  constexpr int *p = &gi;
  constexpr int n = 7;
  const int m = 8;
  auto f = [] { usep(p); return n + m; };
// CHECK-LABEL: root fK4()::(lambda)::operator() lambda
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: call direct usep [&Global(gi)] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B4
// CHECK:  B2
// CHECK-NEXT: %1 = compute [num, num]  ;{{.*}}
// CHECK-NEXT: ret [%1]  ;{{.*}}
// CHECK-NEXT: goto -> B3
  return f();
}
int fK5() {
// CHECK-LABEL: root fK5 function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: store init Local(p) [&Global(gi)]  ;{{.*}}
// CHECK-NEXT: decl Local(p)  ;{{.*}}
// CHECK-NEXT: call direct fK5()::L::h throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B3
// CHECK:  B2
// CHECK-NEXT: ret [num]  ;{{.*}}
// CHECK-NEXT: ends [Local(p)]  ;{{.*}}
// CHECK-NEXT: goto -> B4
// CHECK:  B3
// CHECK-NEXT: unwound [Local(p)]  ;{{.*}}
// CHECK-NEXT: goto -> B5
  constexpr int *p = &gi;
  struct L { static void h() { usep(p); } };
// CHECK-LABEL: root fK5()::L::h function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: call direct usep [&Global(gi)] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B3
// CHECK-LABEL: root std::source_location::current(p) default-argument
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: ret [&StaticLiteral(SourceLocExpr)]  ;{{.*}}
// CHECK-NEXT: goto -> B2
  L::h();
  return 0;
}

// #5: an immediate invocation in a default's root never runs.
void logit(int x, std::source_location l = std::source_location::current());
void fLog() { logit(1); }
// CHECK-LABEL: root fLog function
// CHECK-NEXT: context 1 default-argument in 0
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: default Temporary#1(CXXDefaultArgExpr) l  ;{{.*}} ctx 1
// CHECK-NEXT: decl Temporary#1(CXXDefaultArgExpr)  ;{{.*}}
// CHECK-NEXT: call direct logit [num, obj Temporary#1(CXXDefaultArgExpr)] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B3
// CHECK:  B2
// CHECK-NEXT: ends [Temporary#1(CXXDefaultArgExpr)]  ;{{.*}}
// CHECK-NEXT: goto -> B4
// CHECK:  B3
// CHECK-NEXT: unwound [Temporary#1(CXXDefaultArgExpr)]  ;{{.*}}
// CHECK-NEXT: goto -> B5
// CHECK-LABEL: root logit(l) default-argument
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: store init ReturnSlot.Field(i) [unknown]  ;{{.*}}
// CHECK-NEXT: goto -> B2
// CHECK:  B2
// CHECK-NEXT: ret [obj ReturnSlot]  ;{{.*}}
// CHECK-NEXT: goto -> B3

// #6: an immediate-escalated function is no root.
consteval int id(int x) { return x; }
template <class T> constexpr int esc(T x) { return id(x); }
int fEsc() { return esc(1); }
// CHECK-LABEL: root fEsc function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: ret [num]  ;{{.*}}
// CHECK-NEXT: goto -> B2

// #7: a static-storage variable with constant initialization stores its
// value; nothing runs.
constexpr int cf(int x) { return x + 1; }
// CHECK-LABEL: root cf function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(x) x  ;{{.*}}
// CHECK-NEXT: decl Local(x)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(x)  ;{{.*}}
// CHECK-NEXT: %2 = compute [%1, num]  ;{{.*}}
// CHECK-NEXT: ret [%2]  ;{{.*}}
// CHECK-NEXT: goto -> B2
constinit int gc = cf(1);
// CHECK-LABEL: root gc initializer
// CHECK:  B0 entry
// CHECK-NEXT: store init Global(gc) [num]  ;{{.*}}
// CHECK-NEXT: goto -> B1
const int gk = cf(2);
// CHECK-LABEL: root gk initializer
// CHECK:  B0 entry
// CHECK-NEXT: store init Global(gk) [num]  ;{{.*}}
// CHECK-NEXT: goto -> B1
void fStatic() { static int *s = &gi; usep(s); }
// CHECK-LABEL: root fStatic function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: store init Global(s) [&Global(gi)]  ;{{.*}}
// CHECK-NEXT: %1 = load Global(s)  ;{{.*}}
// CHECK-NEXT: call direct usep [%1] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B3

// #8: a `noexcept` boundary ends the exceptional chain at a terminate.
void fN6() { try { [&]() noexcept { use(1); }(); } catch (...) { use(2); } }
// CHECK-LABEL: root fN6 function
// CHECK-NEXT: context 1 inlined-lambda in 0
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: mkclosure Temporary#1(MaterializeTemporaryExpr) <anonymous>  ;{{.*}}
// CHECK-NEXT: decl Temporary#1(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: goto -> B2
// CHECK:  B2
// CHECK-NEXT: call direct use [num] throws  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B3 !B4
// CHECK:  B3
// CHECK-NEXT: ends [Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}}
// CHECK-NEXT: goto -> B5
// CHECK:  B4
// CHECK-NEXT: terminate
void fN1() noexcept { use(3); }
// CHECK-LABEL: root fN1 function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: call direct use [num] throws  ;{{.*}}
// CHECK-NEXT: goto -> B3 !B2
// CHECK:  B2
// CHECK-NEXT: terminate

// #9: a function's address made a value: `formfn`, also through a constant
// and a reference; a function reference is the function. A constant variable
// read without an odr-use doesn't form what it designates again: that was
// formed where it was initialized, and what it gives is unknown.
void fn();
void callf(void (&f)());
consteval auto fptr() { return &fn; }
void fF1() { constexpr auto f = &fn; callf(*f); }
// CHECK-LABEL: root fF1 function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: formfn fn  ;{{.*}}
// CHECK-NEXT: store init Local(f) [fn fn]  ;{{.*}}
// CHECK-NEXT: decl Local(f)  ;{{.*}}
// CHECK-NEXT: [[D:%[0-9]+]] = deref unknown  ;{{.*}}
// CHECK-NEXT: [[A:%[0-9]+]] = addr [[D]]  ;{{.*}}
// CHECK-NEXT: call direct callf [[[A]]] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B3
// CHECK:  B2
// CHECK-NEXT: ends [Local(f)]  ;{{.*}}
// CHECK-NEXT: goto -> B4
// CHECK:  B3
// CHECK-NEXT: unwound [Local(f)]  ;{{.*}}
// CHECK-NEXT: goto -> B5
void fF2() { void (&fr)() = fn; callf(fr); }
// CHECK-LABEL: root fF2 function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: formfn fn  ;{{.*}}
// CHECK-NEXT: store bind Local(fr) [fn fn]  ;{{.*}}
// CHECK-NEXT: decl Local(fr)  ;{{.*}}
// CHECK-NEXT: %1 = load Local(fr)  ;{{.*}}
// CHECK-NEXT: %2 = addr %1  ;{{.*}}
// CHECK-NEXT: call direct callf [%2] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B3
// CHECK:  B2
// CHECK-NEXT: ends [Local(fr)]  ;{{.*}}
// CHECK-NEXT: goto -> B4
// CHECK:  B3
// CHECK-NEXT: unwound [Local(fr)]  ;{{.*}}
// CHECK-NEXT: goto -> B5
void fF3() { auto f = fptr(); f(); }
// CHECK-LABEL: root fF3 function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: formfn fn  ;{{.*}}
// CHECK-NEXT: store init Local(f) [fn fn]  ;{{.*}}
// CHECK-NEXT: decl Local(f)  ;{{.*}}
// CHECK-NEXT: %1 = load Local(f)  ;{{.*}}
// CHECK-NEXT: call indirect via %1 throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B3
// CHECK:  B2
// CHECK-NEXT: ends [Local(f)]  ;{{.*}}
// CHECK-NEXT: goto -> B4
// CHECK:  B3
// CHECK-NEXT: unwound [Local(f)]  ;{{.*}}
// CHECK-NEXT: goto -> B5

// #10: an atomic builtin, by its ID, is an `unknown`; one written as a call that the builtin table doesn't list is a
// call by its declaration (Assignment 35, design (a)), here not throwing: clang declares it nothrow.
void fAtomic(long *p) { use(__sync_val_compare_and_swap(p, 1, 2)); }
// CHECK-LABEL: root fAtomic function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(p) p  ;{{.*}}
// CHECK-NEXT: decl Local(p)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(p)  ;{{.*}}
// CHECK-NEXT: %2 = compute [num]  ;{{.*}}
// CHECK-NEXT: %3 = compute [num]  ;{{.*}}
// CHECK-NEXT: %4 = call direct __sync_val_compare_and_swap_8 [%1, %2, %3]  ;{{.*}}
// CHECK-NEXT: %5 = compute [%4]  ;{{.*}}
// CHECK-NEXT: call direct use [%5] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B3

// #12: a virtual call on a folded reference to a complete object is direct.
struct B { virtual int vf(); virtual ~B(); };
// CHECK-LABEL: root B::B function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
struct C : B { int vf() override; };
// CHECK-LABEL: root C::~C function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: ends [This.Base(B) B::~B]  ;{{.*}}
// CHECK-NEXT: goto -> B2
// CHECK-LABEL: root C::C function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: construct This.Base(B) B::B  ;{{.*}}
// CHECK-NEXT: initdone This.Base(B)  ;{{.*}}
// CHECK-NEXT: goto -> B2
struct Holder { C m; };
void fDyn(Holder &hd) { C local; B &br = local; br.vf(); hd.m.vf(); }
// CHECK-LABEL: root fDyn function
// CHECK:  B0 entry
// CHECK-NEXT: param ParamReferent(hd) hd  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: construct Local(local) C::C  ;{{.*}}
// CHECK-NEXT: decl Local(local)  ;{{.*}}
// CHECK-NEXT: %3 = call direct C::vf [Local(local).Base(B)] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B5
// CHECK:  B2
// CHECK-NEXT: %4 = call direct C::vf [ParamReferent(hd).Field(m)] throws  ;{{.*}}
// CHECK-NEXT: goto -> B3 !B4
// CHECK:  B3
// CHECK-NEXT: ends [Local(local) C::~C]  ;{{.*}}
// CHECK-NEXT: goto -> B6
// CHECK:  B4
// CHECK-NEXT: unwound [Local(local)]  ;{{.*}}
// CHECK-NEXT: goto -> B7
// CHECK:  B5
// CHECK-NEXT: unwound [Local(local)]  ;{{.*}}
// CHECK-NEXT: goto -> B7

// #3, #13, #14: `asm goto` and `#embed` refuse the root; a refusal from a
// default is located at the use.
void fAsmGoto() { asm goto("" :::: out); out: use(1); }
// CHECK-LABEL: root fAsmGoto refused: an asm goto
// CHECK-SAME: {{^}} @[[@LINE-2]]:19
struct ArrayHolder { int a[3]; };
void take(ArrayHolder x = {.a = {[1] = 2}});
void fUser() {
  use(1);
  take();
// CHECK-LABEL: root fUser refused: a designated initializer of an array element
// CHECK-SAME: {{^}} @[[@LINE-5]]:34
}

