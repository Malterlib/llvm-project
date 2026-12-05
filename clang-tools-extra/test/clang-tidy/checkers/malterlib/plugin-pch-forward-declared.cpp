// A template only declared in a precompiled header and defined in the compile
// that includes it, `template <typename t_CValue> struct TCGen;`, and a member
// function of a class template of the header defined in the compile: what the
// compile instantiates of them is checked as without the header. The
// traversal visits a template's instantiations with its first declaration,
// which here is the header's, outside what the compile checks; the
// definitions are in a namespace the compile checks whole. What the header's
// compile and this one report together is what this compile reports without
// the header.
// REQUIRES: malterlib-plugin
// RUN: rm -rf %t.dir && mkdir -p %t.dir
// RUN: %clang -fplugin-arg-malterlib-options-file=%S/Inputs/ClangTidyOptions.yaml -std=c++23 -fpch-instantiate-templates -fplugin-arg-malterlib-checks='-*,malterlib-actor-phase' '-fplugin-arg-malterlib-header-filter=plugin-pch-forward-declared' -I %S/Inputs -x c++-header %S/Inputs/plugin-pch-forward-declared.h -o %t.dir/header.pch > %t.dir/header.txt 2>&1
// RUN: %clang -fplugin-arg-malterlib-options-file=%S/Inputs/ClangTidyOptions.yaml -std=c++23 -fpch-instantiate-templates -fplugin-arg-malterlib-checks='-*,malterlib-actor-phase' '-fplugin-arg-malterlib-header-filter=plugin-pch-forward-declared' -I %S/Inputs -fsyntax-only -include-pch %t.dir/header.pch %s > %t.dir/pch.txt 2>&1
// RUN: %clang -fplugin-arg-malterlib-options-file=%S/Inputs/ClangTidyOptions.yaml -std=c++23 -fpch-instantiate-templates -fplugin-arg-malterlib-checks='-*,malterlib-actor-phase' '-fplugin-arg-malterlib-header-filter=plugin-pch-forward-declared' -I %S/Inputs -fsyntax-only %s > %t.dir/nopch.txt 2>&1
// RUN: cat %t.dir/header.txt %t.dir/pch.txt | grep -E '(warning|error): ' | sed 's|^.*/||' | sort > %t.dir/pch.reports
// RUN: grep -E '(warning|error): ' %t.dir/nopch.txt | sed 's|^.*/||' | sort > %t.dir/nopch.reports
// RUN: diff %t.dir/pch.reports %t.dir/nopch.reports
// RUN: FileCheck --input-file=%t.dir/nopch.reports --implicit-check-not=warning: --implicit-check-not=error: %s

// The reports, sorted:
// CHECK: plugin-pch-forward-declared-definitions.h:15:15: warning: 'g_pStatic' is declared to point to what has static storage duration (DMibStaticStorage){{.*}}[malterlib-actor-phase]
// CHECK-NEXT: plugin-pch-forward-declared-definitions.h:27:15: warning: 'g_pStatic' is declared to point to what has static storage duration (DMibStaticStorage){{.*}}[malterlib-actor-phase]
// CHECK-NEXT: plugin-pch-forward-declared-definitions.h:41:15: warning: 'g_pStatic' is declared to point to what has static storage duration (DMibStaticStorage){{.*}}[malterlib-actor-phase]

#include "plugin-pch-forward-declared.h"
#include "plugin-pch-forward-declared-definitions.h"

void fg_Use() {
  NForward::TCGen<int>().f_Store();
  NForward::TCGen<int>().f_Read();
  NForward::fg_Store(1);
  NForward::fg_Read(1);
  NForward::TCHeld<int>().f_Store();
  NForward::TCHeld<int>().f_Read();
}
