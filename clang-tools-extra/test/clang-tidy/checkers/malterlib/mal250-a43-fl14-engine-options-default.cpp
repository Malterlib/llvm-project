// RUN: not clang-tidy --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new, malterlib-actor-phase.DebugExclusions: engine}}" --checks='-*,malterlib-actor-phase' %s -- -std=c++23 -I %S/Inputs 2>&1 | FileCheck --check-prefix=CHECK-ENGINE %s
// RUN: not clang-tidy --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-coroutine-lambda-call.NewEngineRules: 'DMibKeepGivenFunction', malterlib-coroutine-lambda-call.DebugExclusions: engine}}" --checks='-*,malterlib-coroutine-lambda-call' %s -- -std=c++23 -I %S/Inputs 2>&1 | FileCheck --check-prefix=CHECK-RULES %s

// Fix list 14 item 7, as it is since the engine options were removed (Assignment 54 item 3b): a removed option is
// reported and changes nothing: the check runs as it does without it (the new engine for DMibStaticStorage and
// DMibKeepsGivenFunction here).
// CHECK-ENGINE-DAG: error: the option 'malterlib-actor-phase.Engine' was removed
// CHECK-ENGINE-DAG: exclusion-engine ran
// CHECK-RULES-DAG: error: the option 'malterlib-coroutine-lambda-call.NewEngineRules' was removed
// CHECK-RULES-DAG: exclusion-engine ran

#include "malterlib-actor-phase.h"

struct CD { int m_Value = 0; };
inline CD g_D;
DMibStaticStorage inline CD *g_pS = &g_D;
struct CRun { void operator () () const; };
DMibKeepsGivenFunction NMib::NConcurrency::TCFuture<int> fg_Keeps(CRun _f);
DMibKeepsGivenFunction NMib::NConcurrency::TCFuture<int> fg_KeepsOn(CRun _f) { return fg_Keeps(_f); }
