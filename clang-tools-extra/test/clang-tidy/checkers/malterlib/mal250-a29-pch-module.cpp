// RUN: rm -rf %t.dir && mkdir -p %t.dir
// RUN: %clang -x c++-header -std=c++23 -nostdinc++ -isystem %S/../Inputs/Headers/std -I %S/Inputs %S/Inputs/mal250-a29-module/actor.h -o %t.dir/actor.h.pch
// RUN: clang-tidy --checks='-*,malterlib-actor-phase' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" %s -- -std=c++23 -nostdinc++ -isystem %S/../Inputs/Headers/std -I %S/Inputs -include-pch %t.dir/actor.h.pch > %t.implicit1.txt 2>&1 && FileCheck --input-file=%t.implicit1.txt %s --check-prefix=NEW --implicit-check-not="warning:" && grep -E 'warning:' %t.implicit1.txt | count 13
// RUN: clang-tidy --checks='-*,malterlib-actor-phase' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" %s -- -std=c++23 -nostdinc++ -isystem %S/../Inputs/Headers/std -I %S/Inputs -fmodules -fimplicit-module-maps -fmodules-cache-path=%t.dir/cache-new > %t.implicit2.txt 2>&1 && FileCheck --input-file=%t.implicit2.txt %s --check-prefix=NEW --implicit-check-not="warning:" && grep -E 'warning:' %t.implicit2.txt | count 13
// RUN: clang-tidy --checks='-*,malterlib-actor-phase' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: old}}" %s -- -std=c++23 -nostdinc++ -isystem %S/../Inputs/Headers/std -I %S/Inputs -include-pch %t.dir/actor.h.pch > %t.implicit3.txt 2>&1 && FileCheck --input-file=%t.implicit3.txt %s --check-prefix=OLD --implicit-check-not="warning:" && grep -E 'warning:' %t.implicit3.txt | count 9
// RUN: clang-tidy --checks='-*,malterlib-actor-phase' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: old}}" %s -- -std=c++23 -nostdinc++ -isystem %S/../Inputs/Headers/std -I %S/Inputs -fmodules -fimplicit-module-maps -fmodules-cache-path=%t.dir/cache-old > %t.implicit4.txt 2>&1 && FileCheck --input-file=%t.implicit4.txt %s --check-prefix=OLD --implicit-check-not="warning:" && grep -E 'warning:' %t.implicit4.txt | count 9
// RUN: clang-tidy --checks='-*,malterlib-actor-phase,malterlib-cast-away-const' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new, malterlib-cast-away-const.Enabled: true}}" %s -- -std=c++23 -nostdinc++ -isystem %S/../Inputs/Headers/std -I %S/Inputs -include-pch %t.dir/actor.h.pch > %t.implicit5.txt 2>&1 && FileCheck --input-file=%t.implicit5.txt %s --check-prefix=BOTH --implicit-check-not="warning:" && grep -E 'warning:' %t.implicit5.txt | count 14
// RUN: clang-tidy --checks='-*,malterlib-actor-phase,malterlib-cast-away-const' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new, malterlib-cast-away-const.Enabled: true}}" %s -- -std=c++23 -nostdinc++ -isystem %S/../Inputs/Headers/std -I %S/Inputs -fmodules -fimplicit-module-maps -fmodules-cache-path=%t.dir/cache-both > %t.implicit6.txt 2>&1 && FileCheck --input-file=%t.implicit6.txt %s --check-prefix=BOTH --implicit-check-not="warning:" && grep -E 'warning:' %t.implicit6.txt | count 14
// With malterlib-cast-away-const enabled (BOTH), the cast of a call's result in f06 is its report, not the flow
// rules' type-keyed one:
// BOTH-DAG: mal250-a29-h3.h:139:63: warning: const is taken away here from what '_p' points to, which its
// BOTH-DAG: mal250-a29-module{{[/\\]}}actor.h:20:24: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMi

// Assignment 29 (the third audit of DMibActorEntriesOf, its part 3 (a)): the annotated declarations only in a
// precompiled header and in a clang module (Inputs/mal250-a29-module/), the member functions here; each RUN line runs
// one engine with one of the two. The shortcut keyed by the annotations must not skip the translation unit, and the
// fallback that names a slot of a const-removed type must find the declarations the header holds. The new engine
// reports every wrong function (f06 and f08, a call result cast back and a direct cast back of the first rule, are its
// gains); neither reports a correct one. The header's own inline bug is reported by both.
// NEW-DAG: mal250-a29-module{{[/\\]}}actor.h:20:24: warning: 'mp_pCur' is declared to point to an entry
// OLD-DAG: mal250-a29-module{{[/\\]}}actor.h:20:24: warning: 'mp_pCur' is declared to point to an entry
#include "mal250-a29-module/actor.h"
//@ W f01-foreign-store
void CPApp::f01() { mp_pCur = &g_Foreign; }
// NEW-DAG: mal250-a29-pch-module.cpp:[[@LINE-1]]:31: warning: 'mp_pCur' is declared to point to an entry
// OLD-DAG: mal250-a29-pch-module.cpp:[[@LINE-2]]:31: warning: 'mp_pCur' is declared to point to an entry
// BOTH-DAG: mal250-a29-pch-module.cpp:[[@LINE-3]]:31: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMi
//@ W f02-foreign-insert
void CPApp::f02() { mp_Free.f_InsertLast(&g_Foreign); }
// NEW-DAG: mal250-a29-pch-module.cpp:[[@LINE-1]]:42: warning: 'mp_Free' is declared to hold entries
// OLD-DAG: mal250-a29-pch-module.cpp:[[@LINE-2]]:42: warning: 'mp_Free' is declared to hold entries
// BOTH-DAG: mal250-a29-pch-module.cpp:[[@LINE-3]]:42: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActo
//@ W f03-foreign-parameter
void CPApp::f03() { fp_Take(&g_Foreign); }
// NEW-DAG: mal250-a29-pch-module.cpp:[[@LINE-1]]:29: warning: '_p' is declared to point to an entry
// OLD-DAG: mal250-a29-pch-module.cpp:[[@LINE-2]]:29: warning: '_p' is declared to point to an entry
// BOTH-DAG: mal250-a29-pch-module.cpp:[[@LINE-3]]:29: warning: '_p' is declared to point to an entry of 'mp_Pool' (DMibActo
//@ W f04-slot-view-kept
void CPApp::f04() { CEntry **p = &mp_pCur; *p = &g_Foreign; }
// NEW-DAG: mal250-a29-pch-module.cpp:[[@LINE-1]]:34: warning: 'mp_pCur' is declared to point to an entry
// OLD-DAG: mal250-a29-pch-module.cpp:[[@LINE-2]]:34: warning: 'mp_pCur' is declared to point to an entry
// BOTH-DAG: mal250-a29-pch-module.cpp:[[@LINE-3]]:34: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMi
//@ W f05-unconst-comma
void CPApp::f05() { CEntry *const *pc = (fg_Nop(), &mp_pCur); *const_cast<CEntry **>(pc) = &g_Foreign; }
// NEW-DAG: mal250-a29-pch-module.cpp:[[@LINE-1]]:41: warning: 'mp_pCur' is declared to point to an entry
// NEW-DAG: mal250-a29-pch-module.cpp:[[@LINE-2]]:64: warning: 'mp_pCur' is declared to point to an entry
// OLD-DAG: mal250-a29-pch-module.cpp:[[@LINE-3]]:52: warning: 'mp_pCur' is declared to point to an entry
// BOTH-DAG: mal250-a29-pch-module.cpp:[[@LINE-4]]:41: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMi
// BOTH-DAG: mal250-a29-pch-module.cpp:[[@LINE-5]]:64: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMi
//@ W f06-unconst-direct-call-result
void CPApp::f06() const { *const_cast<CEntry **>(fg_ConstSlot()) = &g_Foreign; }
// NEW-DAG: mal250-a29-pch-module.cpp:[[@LINE-1]]:28: warning: '_p' is declared to point to an entry
// BOTH-DAG: mal250-a29-pch-module.cpp:[[@LINE-2]]:28: warning: const is taken away here from what 'fg_ConstSlot' returns, w
//@ W f07-static-foreign
void CPApp::f07() { char c = 0; g_ps = &c; }
// NEW-DAG: mal250-a29-pch-module.cpp:[[@LINE-1]]:40: warning: 'g_ps' is declared to point to what has static storage
// OLD-DAG: mal250-a29-pch-module.cpp:[[@LINE-2]]:40: warning: 'g_ps' is declared to point to what has static storage
// BOTH-DAG: mal250-a29-pch-module.cpp:[[@LINE-3]]:40: warning: 'g_ps' is declared to point to what has static storage durat
//@ W f08-static-unconst
void CPApp::f08() { char c = 0; TVS const *pc = &g_ps; *const_cast<TVS *>(pc) = &c; }
// NEW-DAG: mal250-a29-pch-module.cpp:[[@LINE-1]]:57: warning: 'g_ps' is declared to point to what has static storage
// BOTH-DAG: mal250-a29-pch-module.cpp:[[@LINE-2]]:57: warning: 'g_ps' is declared to point to what has static storage durat
//@ W f09-other-object
void CPApp::f09() { CPApp *pO = nullptr; mp_pCur = pO->fp_First(); }
// NEW-DAG: mal250-a29-pch-module.cpp:[[@LINE-1]]:52: warning: 'mp_pCur' is declared to point to an entry
// OLD-DAG: mal250-a29-pch-module.cpp:[[@LINE-2]]:52: warning: 'mp_pCur' is declared to point to an entry
// BOTH-DAG: mal250-a29-pch-module.cpp:[[@LINE-3]]:52: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMi
//@ W f10-collection-view-kept
void CPApp::f10() { TIC &r = mp_Free; r.f_InsertLast(&g_Foreign); }
// NEW-DAG: mal250-a29-pch-module.cpp:[[@LINE-1]]:30: warning: 'mp_Free' is declared to hold entries
// NEW-DAG: mal250-a29-pch-module.cpp:[[@LINE-2]]:54: warning: 'mp_Free' is declared to hold entries
// OLD-DAG: mal250-a29-pch-module.cpp:[[@LINE-3]]:30: warning: 'mp_Free' is declared to hold entries
// BOTH-DAG: mal250-a29-pch-module.cpp:[[@LINE-4]]:30: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActo
// BOTH-DAG: mal250-a29-pch-module.cpp:[[@LINE-5]]:54: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActo
//@ C c01-own-entry
void CPApp::c01() { mp_pCur = fp_First(); }
//@ C c02-null
void CPApp::c02() { mp_pCur = nullptr; mp_Free.f_InsertLast(mp_Pool.f_GetFirst()); }
//@ C c03-static
void CPApp::c03() { g_ps = &gc_CS; }
