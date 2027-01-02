// Test without serialization:
// RUN: %clang_cc1 -std=c++26 -triple x86_64-unknown-unknown -ast-dump %s | FileCheck %s
//
// Test with serialization:
// RUN: %clang_cc1 -std=c++26 -triple x86_64-unknown-unknown -emit-pch -o %t %s
// RUN: %clang_cc1 -x c++ -std=c++26 -triple x86_64-unknown-unknown -include-pch %t -ast-dump-all /dev/null \
// RUN: | sed -e "s/ <undeserialized declarations>//" -e "s/ imported//" \
// RUN: | FileCheck %s

void foo(int);

// The expansions name the parameter of the pattern in the pattern, and that of
// the instantiated function in the instantiation.

// CHECK-LABEL: FunctionTemplateDecl {{.*}} test
// CHECK:       FunctionDecl {{.*}} test 'void (T)'
// CHECK-NEXT:    ParmVarDecl [[PATTERN:0x[0-9a-f]+]] {{.*}} param 'T'
// CHECK:         CXXExpansionStmtInstantiation
// CHECK:           DeclRefExpr {{.*}} 'T' lvalue ParmVar [[PATTERN]] 'param' 'T'
// CHECK:           DeclRefExpr {{.*}} 'T' lvalue ParmVar [[PATTERN]] 'param' 'T'
// CHECK:       FunctionDecl {{.*}} test 'void (int)' {{.*}}instantiation
// CHECK:         ParmVarDecl [[INST:0x[0-9a-f]+]] {{.*}} param 'int'
// CHECK:         CXXExpansionStmtInstantiation
// CHECK:           DeclRefExpr {{.*}} 'int' lvalue ParmVar [[INST]] 'param' 'int'
// CHECK:           DeclRefExpr {{.*}} 'int' lvalue ParmVar [[INST]] 'param' 'int'
template <typename T>
void test(T param) {
  template for (auto x : {1, 2}) {
    foo(param);
  }
}

template void test(int);

// The same is true for a nested requirement in the statement. Its substitution
// makes a copy of the parameter, which must not be named.

// CHECK-LABEL: FunctionTemplateDecl {{.*}} test_requirement
// CHECK:       FunctionDecl {{.*}} test_requirement 'void (T)'
// CHECK-NEXT:    ParmVarDecl [[PATTERN:0x[0-9a-f]+]] {{.*}} param 'T'
// CHECK:         CXXExpansionStmtInstantiation
// CHECK:           NestedRequirement
// CHECK:             DeclRefExpr {{.*}} 'T' lvalue ParmVar [[PATTERN]] 'param' 'T'
// CHECK:       FunctionDecl {{.*}} test_requirement 'void (int)' {{.*}}instantiation
// CHECK:         ParmVarDecl [[INST:0x[0-9a-f]+]] {{.*}} param 'int'
// CHECK:         CXXExpansionStmtInstantiation
// CHECK:           NestedRequirement {{.*}} satisfied
// CHECK:             DeclRefExpr {{.*}} 'int' lvalue ParmVar [[INST]] 'param' 'int'
template <typename T>
void test_requirement(T param) {
  template for (auto x : {1}) {
    (void)requires { requires sizeof(param) + sizeof(x) == 8; };
  }
}

template void test_requirement(int);

// A lambda in the statement is rebuilt by each expansion, and its body names
// the parameter of the rebuilt lambda.

// CHECK-LABEL: FunctionDecl {{.*}} test_lambda 'void ()'
// CHECK:         CXXExpansionStmtInstantiation
// CHECK:           CXXMethodDecl {{.*}} operator() 'int (int) const'
// CHECK-NEXT:        ParmVarDecl [[INNER:0x[0-9a-f]+]] {{.*}} v 'int'
// CHECK:             DeclRefExpr {{.*}} 'int' lvalue ParmVar [[INNER]] 'v' 'int'
// CHECK:         CXXExpansionStmtInstantiation
// CHECK:           CXXMethodDecl {{.*}} operator() 'int (int) const'
// CHECK-NEXT:        ParmVarDecl [[OUTER:0x[0-9a-f]+]] {{.*}} v 'int'
// CHECK:             DeclRefExpr {{.*}} 'int' lvalue ParmVar [[OUTER]] 'v' 'int'
void test_lambda() {
  template for (auto x : {1}) {
    template for (auto y : {1}) {
      foo([](int v) { return v; }(y));
    }
  }
}
