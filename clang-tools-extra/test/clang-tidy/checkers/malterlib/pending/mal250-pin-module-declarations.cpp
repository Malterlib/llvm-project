// RUN: rm -fr %t
// RUN: mkdir %t
// RUN: split-file %s %t
// RUN: %clang --target=x86_64-unknown-linux-gnu -std=c++23 -x c++-module %t/a.cpp --precompile -o %t/a.pcm
// RUN: %check_clang_tidy -std=c++23 %t/b.cpp malterlib-actor-phase %t/b -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml'}}" -- --target=x86_64-unknown-linux-gnu -x c++-module -fmodule-file=a=%t/a.pcm

// [1.1.1] In a program of modules every reachable declaration of an exported function says the same; differing ones are a misuse
// (R56, B1). W: reported, C: clean.

//--- a.cpp
export module a;
export extern "C++" void fg_Plain(int const &_n);
export extern "C++" void fg_Keep([[clang::annotate("malterlib-keeps-argument")]] int const &_n);
export extern "C++" void fg_Same([[clang::annotate("malterlib-keeps-argument")]] int const &_n);

//--- b.cpp
export module b;
import a;
export extern "C++" void fg_Plain([[clang::annotate("malterlib-keeps-argument")]] int const &_n); // W [1.1.1] declared so only here
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}fg_Plain{{.*}}
export extern "C++" void fg_Keep(int const &_n); // W [1.1.1] not declared so here
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}fg_Keep{{.*}}
export extern "C++" void fg_Same([[clang::annotate("malterlib-keeps-argument")]] int const &_n); // C [1.1.1]
