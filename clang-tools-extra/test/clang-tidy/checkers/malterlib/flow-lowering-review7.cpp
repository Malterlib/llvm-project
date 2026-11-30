// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: dump}}" %s -- -std=c++23 -I %S/Inputs 2>/dev/null | FileCheck %s
// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: count}}" %s -- -std=c++23 -I %S/Inputs 2>/dev/null | FileCheck %s --check-prefix=COUNT

// The seventh review of the lowering: #1 a lambda's static invoker is not a
// root (code generation fills its body); #3 the result object of a class
// read by `va_arg` or an atomic builtin holds what can't be told; #5 `delete`
// through a virtual destructor frees by the dynamic type's `operator delete`,
// what can't be told. The verifier: a non-void root's normal exits pass a
// `ret` (no violation below).
#include <stdarg.h>
int g_A, g_B;
void use(int *);
int *k1() { int *(*fp)(int *) = [](int *q) { use(q); return &g_B; }; return fp(&g_A); }
// CHECK-NOT: root k1()::(lambda)::__invoke
// CHECK-LABEL: root k1 function
// CHECK: call indirect via
struct A2 { int *a; int *b; };
A2 fg_Read(int n, ...) { va_list ap; va_start(ap, n); A2 v = va_arg(ap, A2); va_end(ap); return v; }
// CHECK-LABEL: root fg_Read function
// CHECK: store init Local(v) [unknown]  ;{{.*}}
_Atomic A2 ga;
A2 fg_Load() { A2 v = __c11_atomic_load(&ga, 5); return v; }
// CHECK-LABEL: root fg_Load function
// CHECK: unknown AtomicExpr [&Global(ga), num]  ;{{.*}}
// CHECK-NEXT: store init Local(v) [unknown]  ;{{.*}}
struct B { virtual ~B(); };
struct D : B { ~D() override; static void operator delete(void *); };
void fg_Delete(B *p) { delete p; }
// CHECK-LABEL: root fg_Delete function
// CHECK: unknown CXXDeleteExpr [%1]  ;{{.*}}
void fg_GlobalDelete(B *p) { ::delete p; }
// CHECK-LABEL: root fg_GlobalDelete function
// CHECK: call direct operator delete
// COUNT-NOT: lowering-verify {{[0-9]+}}
// COUNT: lowering-verify-roots
