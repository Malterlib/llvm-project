// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugEffects: dump}}" %s -- --target=aarch64-unknown-linux-gnu -std=c++2c -I %S/Inputs > %t.implicit1.txt 2>&1 && FileCheck --input-file=%t.implicit1.txt %s --implicit-check-not='warning: missing' --implicit-check-not='flow-graph none' && not grep -E 'warning: missing' %t.implicit1.txt && not grep -E 'flow-graph none' %t.implicit1.txt

// What the effect table says of the shapes whose operands it gave wrongly or
// left out: each is one class of statement, and each snippet checks what the
// table gives of it, beside what the other uses of the same class give.

#include "malterlib-concurrency.h"

namespace std {
template <typename t_CType> struct tuple_size;
template <unsigned long t_Index, typename t_CType> struct tuple_element;
} // namespace std

namespace NTable {
using NMib::NConcurrency::TCFuture;
TCFuture<int> fg_Work();
struct CObject {
  int m_Value;
  int &m_Reference;
  explicit operator bool() const;
  int f_Get() const;
};
CObject fg_Make();
struct CPair {
  int *m_pFirst;
  int *m_pSecond;
};
struct CTuple {
  template <unsigned long t_Index> int &get();
};
struct CTask {
  struct promise_type {
    CTask get_return_object();
    std::suspend_never initial_suspend();
    std::suspend_never final_suspend() noexcept;
    void return_void();
    void unhandled_exception();
  };
};
} // namespace NTable

template <> struct std::tuple_size<NTable::CTuple> {
  static constexpr unsigned long value = 2;
};
template <unsigned long t_Index>
struct std::tuple_element<t_Index, NTable::CTuple> {
  using type = int &;
};

namespace NTable {
// `x ?: y` of a class: the condition is the conversion of the common
// expression, the true arm a copy made of it, which is the result, not the
// common expression itself.
namespace N1 { CObject f(CObject &x) { return x ?: fg_Make(); } }
// CHECK-DAG: :[[@LINE-1]]:{{[0-9]+}}: warning: effect BinaryConditionalOperator Condition DeclRefExpr 'x' seq 0
// CHECK-DAG: :[[@LINE-2]]:{{[0-9]+}}: warning: effect BinaryConditionalOperator Condition ImplicitCastExpr 'x' seq 0
// CHECK-DAG: :[[@LINE-3]]:{{[0-9]+}}: warning: effect BinaryConditionalOperator Forward CXXConstructExpr 'x' seq 1
// CHECK-DAG: :[[@LINE-4]]:{{[0-9]+}}: warning: effect BinaryConditionalOperator Forward CallExpr 'fg_Make()' seq 1
// CHECK-DAG: :[[@LINE-5]]:{{[0-9]+}}: warning: effect OpaqueValueExpr Forward DeclRefExpr 'x' seq 0
// Of a scalar, the true arm is the opaque value, the common expression
// itself, here a glvalue.
namespace N2 { int *f(int *p, int *q) { return p ?: q; } }
// CHECK-DAG: :[[@LINE-1]]:{{[0-9]+}}: warning: effect BinaryConditionalOperator Forward DeclRefExpr 'p' seq 0
// CHECK-DAG: :[[@LINE-2]]:{{[0-9]+}}: warning: effect BinaryConditionalOperator Unevaluated OpaqueValueExpr 'p' seq 0

// `co_return` of braces: what is returned is the list converted to the
// parameter of `return_value`, not the braces as written, which aren't
// evaluated besides.
namespace N3 { TCFuture<CPair> f(int *p) { co_return {p, nullptr}; } }
// CHECK-DAG: :[[@LINE-1]]:{{[0-9]+}}: warning: effect CoreturnStmt Unevaluated InitListExpr '{p, nullptr}' seq 0
// CHECK-DAG: :[[@LINE-2]]:{{[0-9]+}}: warning: effect CoreturnStmt Copy InitListExpr '{p, nullptr}' into Return/Return seq 0
// CHECK-DAG: :[[@LINE-3]]:{{[0-9]+}}: warning: effect InitListExpr Copy ImplicitCastExpr 'p' into Field/ObjectOf seq 0
// Of a value, the value, moved.
namespace N4 { TCFuture<int *> f(int *p) { co_return p; } }
// CHECK-DAG: :[[@LINE-1]]:{{[0-9]+}}: warning: effect CoreturnStmt Bind ImplicitCastExpr 'p' into Return/Return seq 0
// Of `return_void`, an operand is a discarded value.
namespace N5 { void fg_Void(); CTask f() { co_return fg_Void(); } }
// CHECK-DAG: :[[@LINE-1]]:{{[0-9]+}}: warning: effect CoreturnStmt Discarded CallExpr 'fg_Void()' seq 0

// The parts of a coroutine in the order the language runs them: the frame
// allocated, the parameters copied, the promise, get_return_object, the
// initial suspension, the body, falling off its end or the exception
// handler, the final suspension, the deallocation, the return to the caller.
namespace N6 { CTask f(int x) { (void)x; co_return; } }
// CHECK-DAG: :[[@LINE-1]]:{{[0-9]+}}: warning: effect CoroutineBodyStmt Statement CallExpr 'f' seq 0
// CHECK-DAG: :[[@LINE-2]]:{{[0-9]+}}: warning: effect CoroutineBodyStmt Statement DeclStmt '{{.*}}' seq 1
// CHECK-DAG: :[[@LINE-3]]:{{[0-9]+}}: warning: effect CoroutineBodyStmt Statement DeclStmt 'f' seq 2
// CHECK-DAG: :[[@LINE-4]]:{{[0-9]+}}: warning: effect CoroutineBodyStmt Statement CXXMemberCallExpr 'f' seq 3
// CHECK-DAG: :[[@LINE-5]]:{{[0-9]+}}: warning: effect CoroutineBodyStmt Statement ExprWithCleanups 'f' seq 4
// CHECK-DAG: :[[@LINE-6]]:{{[0-9]+}}: warning: effect CoroutineBodyStmt Statement CompoundStmt '{ (void)x; co_return; }' seq 5
// CHECK-DAG: :[[@LINE-7]]:{{[0-9]+}}: warning: effect CoroutineBodyStmt Statement CXXMemberCallExpr 'f' seq 6
// CHECK-DAG: :[[@LINE-8]]:{{[0-9]+}}: warning: effect CoroutineBodyStmt Statement ExprWithCleanups 'f' seq 7
// CHECK-DAG: :[[@LINE-9]]:{{[0-9]+}}: warning: effect CoroutineBodyStmt Statement CallExpr 'f' seq 8
// CHECK-DAG: :[[@LINE-10]]:{{[0-9]+}}: warning: effect CoroutineBodyStmt Statement ReturnStmt 'f' seq 9

// `co_await`: the operand is evaluated once, in the common expression; what
// `await_suspend` gives decides whether it suspends.
struct CChoosing {
  bool await_ready() const noexcept;
  bool await_suspend(std::coroutine_handle<>) const noexcept;
  int await_resume() const noexcept;
};
CChoosing fg_Choosing();
namespace N7 { TCFuture<int> f() { co_return co_await fg_Choosing(); } }
// CHECK-DAG: :[[@LINE-1]]:{{[0-9]+}}: warning: effect CoawaitExpr Unevaluated CallExpr 'fg_Choosing()' seq 0
// CHECK-DAG: :[[@LINE-2]]:{{[0-9]+}}: warning: effect CoawaitExpr Bind CXXMemberCallExpr 'co_await fg_Choosing()' into Temporary/FullExpression seq 0
// CHECK-DAG: :[[@LINE-3]]:{{[0-9]+}}: warning: effect CoawaitExpr Condition CXXMemberCallExpr 'co_await' seq 2
// CHECK-DAG: :[[@LINE-4]]:{{[0-9]+}}: warning: effect MaterializeTemporaryExpr Copy CallExpr 'fg_Choosing()' into Temporary/FullExpression seq 0
// Of one that gives nothing, it suspends.
namespace N8 { TCFuture<int> f() { co_return co_await fg_Work(); } }
// CHECK-DAG: :[[@LINE-1]]:{{[0-9]+}}: warning: effect CoawaitExpr Unevaluated CallExpr 'fg_Work()' seq 0
// CHECK-DAG: :[[@LINE-2]]:{{[0-9]+}}: warning: effect CoawaitExpr Discarded CXXMemberCallExpr 'co_await' seq 2

// Through `->`, the object of a member, a member function or a reference
// member is what the pointer points to, as of `.` it is the object: of a
// reference member, the slot read is in what the pointer points to.
namespace N9 { int f(CObject *p, CObject &o) { return p->f_Get() + o.f_Get() + p->m_Reference + o.m_Reference; } }
// CHECK-DAG: :[[@LINE-1]]:{{[0-9]+}}: warning: effect MemberExpr Dereference ImplicitCastExpr 'p' seq 0
// CHECK-DAG: :[[@LINE-2]]:{{[0-9]+}}: warning: effect MemberExpr Forward ImplicitCastExpr 'o' seq 0
// CHECK-DAG: :[[@LINE-3]]:{{[0-9]+}}: warning: effect CXXMemberCallExpr CallObject ImplicitCastExpr 'p' seq 0 pointee
// CHECK-DAG: :[[@LINE-4]]:{{[0-9]+}}: warning: effect CXXMemberCallExpr CallObject ImplicitCastExpr 'o' seq 0 [malterlib
// CHECK-DAG: :[[@LINE-5]]:{{[0-9]+}}: warning: effect MemberExpr Access DeclRefExpr 'o' seq 0 [malterlib
// CHECK-DAG: :[[@LINE-6]]:{{[0-9]+}}: warning: effect MemberExpr Access ImplicitCastExpr 'p' seq 0 pointee
// Through `->*` too.
namespace N10 { int f(CObject *p, int (CObject::*pm)() const) { return (p->*pm)(); } }
// CHECK-DAG: :[[@LINE-1]]:{{[0-9]+}}: warning: effect BinaryOperator Dereference ImplicitCastExpr 'p' seq 0
// CHECK-DAG: :[[@LINE-2]]:{{[0-9]+}}: warning: effect CXXMemberCallExpr CallObject ImplicitCastExpr 'p' seq 0 pointee

// A binding of a tuple-like type: its holding variable, initialized from its
// `get` after what is decomposed.
namespace N11 { int f(CTuple &t) { auto &[a, b] = t; return a + b; } }
// CHECK-DAG: :[[@LINE-1]]:{{[0-9]+}}: warning: effect DeclStmt Bind DeclRefExpr 't' into Variable/Automatic seq 0
// CHECK-DAG: :[[@LINE-2]]:{{[0-9]+}}: warning: effect DeclStmt Bind CXXMemberCallExpr 'a' into Variable/Automatic seq 1
// CHECK-DAG: :[[@LINE-3]]:{{[0-9]+}}: warning: effect DeclStmt Bind CXXMemberCallExpr 'b' into Variable/Automatic seq 2

// The parameter of a handler.
namespace N12 { void fg_Throw(); int f() { try { fg_Throw(); } catch (int e) { return e; } return 0; } }
// CHECK-DAG: :[[@LINE-1]]:{{[0-9]+}}: warning: statement CXXCatchStmt declares e

// `sizeof` of a type of variable length evaluates its sizes.
namespace N13 { unsigned long f(int n) { return sizeof(int[n][n + 1]); } }
// CHECK-DAG: :[[@LINE-1]]:{{[0-9]+}}: warning: effect UnaryExprOrTypeTraitExpr Value ImplicitCastExpr 'n' seq 0
// CHECK-DAG: :[[@LINE-2]]:{{[0-9]+}}: warning: effect UnaryExprOrTypeTraitExpr Value BinaryOperator 'n + 1' seq 0

// A pseudo destructor ends the lifetime of what it is called on.
namespace N14 { using CInt = int; void f(int *p) { p->~CInt(); } }
// CHECK-DAG: :[[@LINE-1]]:{{[0-9]+}}: warning: statement CXXPseudoDestructorExpr ends a lifetime

// What a construction, `new` and `delete` call that no call names.
struct CMade {
  CMade(int);
  ~CMade();
};
namespace N15 { void f() { CMade Made(1); delete new CMade(2); } }
// CHECK-DAG: :[[@LINE-1]]:{{[0-9]+}}: warning: statement CXXConstructExpr calls NTable::CMade::CMade
// CHECK-DAG: :[[@LINE-2]]:{{[0-9]+}}: warning: statement CXXNewExpr calls operator new
// CHECK-DAG: :[[@LINE-3]]:{{[0-9]+}}: warning: statement CXXDeleteExpr calls NTable::CMade::~CMade
// CHECK-DAG: :[[@LINE-4]]:{{[0-9]+}}: warning: statement CXXDeleteExpr calls operator delete
// CHECK-DAG: :[[@LINE-5]]:{{[0-9]+}}: warning: statement CXXDeleteExpr ends a lifetime

// The array an element-wise copy copies is read, element by element, through
// the common expression.
namespace N16 { void f() { int a[2]{}; (void)[a] { return a[0]; }; } }
// CHECK-DAG: :[[@LINE-1]]:{{[0-9]+}}: warning: effect ArrayInitLoopExpr Access DeclRefExpr 'a' seq 0
// CHECK-DAG: :[[@LINE-2]]:{{[0-9]+}}: warning: effect OpaqueValueExpr Forward DeclRefExpr 'a' seq 0

// The last statement of a statement expression, labelled, is its value.
namespace N17 { int f(int x) { return ({ Label: x; }); } }
// CHECK-DAG: :[[@LINE-1]]:{{[0-9]+}}: warning: effect CompoundStmt Forward LabelStmt 'Label: x' seq 0
// CHECK-DAG: :[[@LINE-2]]:{{[0-9]+}}: warning: effect LabelStmt Forward ImplicitCastExpr 'x' seq 0

// `va_arg` reads the list and moves it on.
namespace N18 { int f(int n, ...) { __builtin_va_list l; __builtin_va_start(l, n); int v = __builtin_va_arg(l, int); __builtin_va_end(l); return v; } }
// CHECK-DAG: :[[@LINE-1]]:{{[0-9]+}}: warning: effect VAArgExpr Update DeclRefExpr 'l' seq 0

// A range-based `for` makes the begin iterator before the end one.
namespace N19 { void f(int (&a)[2]) { for (int &e : a) ++e; } }
// CHECK-DAG: :[[@LINE-1]]:{{[0-9]+}}: warning: effect CXXForRangeStmt Statement DeclStmt ':' seq 2
// CHECK-DAG: :[[@LINE-2]]:{{[0-9]+}}: warning: effect CXXForRangeStmt Statement DeclStmt ':' seq 3
} // namespace NTable
