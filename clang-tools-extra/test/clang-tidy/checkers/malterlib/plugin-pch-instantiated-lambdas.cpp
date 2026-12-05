// A lambda in an instantiation that a precompiled header made, with
// -fpch-instantiate-templates, is checked as it is without the header: the
// compile that builds the header checks it there (the plugin checks the
// declarations of a precompiled header when it is built), and the compile
// that includes the header neither checks it again nor takes it as a lambda
// only a type names (whose body nothing reaches), which it would report as
// not analysed. That compile finds such a lambda's class among the
// declarations of the translation unit, and by a type that names it, here the
// arguments of fg_Wrap's instantiation with the closure type of a lambda of an
// inline function of the header. The same for a lambda in a member of an
// explicit instantiation another file makes, instantiated here (TCLimits).
// What the header's compile and this one report together is what this compile
// reports without the header, also with the same instantiations here (USE).
// The generic lambda's call operator this compile instantiates is checked
// here, in both.
// The annotated variable is declared only in the header: with it, the
// compile has no annotated declaration of its own, and the checks take the
// header's as facts.
// REQUIRES: malterlib-plugin
// RUN: rm -rf %t.dir && mkdir -p %t.dir
// RUN: %clang -fplugin-arg-malterlib-options-file=%S/Inputs/ClangTidyOptions.yaml -std=c++23 -fpch-instantiate-templates -fplugin-arg-malterlib-checks='-*,malterlib-actor-phase' '-fplugin-arg-malterlib-header-filter=plugin-pch-instantiated-lambdas\.h' -I %S/Inputs -x c++-header %S/Inputs/plugin-pch-instantiated-lambdas.h -o %t.dir/header.pch > %t.dir/header.txt 2>&1
// RUN: %clang -fplugin-arg-malterlib-options-file=%S/Inputs/ClangTidyOptions.yaml -std=c++23 -fpch-instantiate-templates -fplugin-arg-malterlib-checks='-*,malterlib-actor-phase' '-fplugin-arg-malterlib-header-filter=plugin-pch-instantiated-lambdas\.h' -I %S/Inputs -fsyntax-only -include-pch %t.dir/header.pch %s > %t.dir/plain-pch.txt 2>&1
// RUN: %clang -fplugin-arg-malterlib-options-file=%S/Inputs/ClangTidyOptions.yaml -std=c++23 -fpch-instantiate-templates -fplugin-arg-malterlib-checks='-*,malterlib-actor-phase' '-fplugin-arg-malterlib-header-filter=plugin-pch-instantiated-lambdas\.h' -I %S/Inputs -fsyntax-only %s > %t.dir/plain-nopch.txt 2>&1
// RUN: cat %t.dir/header.txt %t.dir/plain-pch.txt | grep -E '(warning|error): ' | sed 's|^.*/||' | sort > %t.dir/plain-pch.reports
// RUN: grep -E '(warning|error): ' %t.dir/plain-nopch.txt | sed 's|^.*/||' | sort > %t.dir/plain-nopch.reports
// RUN: diff %t.dir/plain-pch.reports %t.dir/plain-nopch.reports
// RUN: FileCheck --input-file=%t.dir/plain-nopch.reports --implicit-check-not=warning: --implicit-check-not=error: %s
// RUN: %clang -fplugin-arg-malterlib-options-file=%S/Inputs/ClangTidyOptions.yaml -std=c++23 -fpch-instantiate-templates -fplugin-arg-malterlib-checks='-*,malterlib-actor-phase' '-fplugin-arg-malterlib-header-filter=plugin-pch-instantiated-lambdas\.h' -I %S/Inputs -fsyntax-only -DUSE -include-pch %t.dir/header.pch %s > %t.dir/use-pch.txt 2>&1
// RUN: %clang -fplugin-arg-malterlib-options-file=%S/Inputs/ClangTidyOptions.yaml -std=c++23 -fpch-instantiate-templates -fplugin-arg-malterlib-checks='-*,malterlib-actor-phase' '-fplugin-arg-malterlib-header-filter=plugin-pch-instantiated-lambdas\.h' -I %S/Inputs -fsyntax-only -DUSE %s > %t.dir/use-nopch.txt 2>&1
// RUN: cat %t.dir/header.txt %t.dir/use-pch.txt | grep -E '(warning|error): ' | sed 's|^.*/||' | sort > %t.dir/use-pch.reports
// RUN: grep -E '(warning|error): ' %t.dir/use-nopch.txt | sed 's|^.*/||' | sort > %t.dir/use-nopch.reports
// RUN: diff %t.dir/use-pch.reports %t.dir/use-nopch.reports
// RUN: FileCheck --input-file=%t.dir/use-nopch.reports --implicit-check-not=warning: --implicit-check-not=error: %s

// The reports, sorted, of each compile without the header, and of the header's
// compile and each compile with it together:
// CHECK: plugin-pch-instantiated-lambdas.h:44:17: warning: 'g_pStatic' is declared to point to what has static storage duration (DMibStaticStorage){{.*}}[malterlib-actor-phase]
// CHECK-NEXT: plugin-pch-instantiated-lambdas.h:62:17: warning: 'g_pStatic' is declared to point to what has static storage duration (DMibStaticStorage){{.*}}[malterlib-actor-phase]
// CHECK-NEXT: plugin-pch-instantiated-lambdas.h:73:17: warning: 'g_pStatic' is declared to point to what has static storage duration (DMibStaticStorage){{.*}}[malterlib-actor-phase]

#include "plugin-pch-instantiated-lambdas.h"

#ifdef USE
void fg_Use() {
  fg_Read(1);
  fg_Store(1);
  TCHolder<int> Holder(1);
  (void)Holder;
}
#endif

void fg_UseGeneric() { fg_MakeGeneric()(1.0); }

void fg_UseStore() { fg_Wrap(fg_MakeStore())->f_Call(); }

char const *fg_UseLimits() { return TCLimits<int>::fs_Get(); }
