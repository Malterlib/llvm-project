// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -nostdinc++ -I %S/Inputs

// What a closure had assigned where an exception leaves it, though it assigns another value before it returns (R186 d): a
// handler around the call can read it. W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
#include "malterlib-concurrency.h"
thread_local int t_V; int g_V; int *g_p; void fg_May(); void fg_No() noexcept; bool fg_B(); struct CRunner { template <typename t_CF> void f_Run(DMibRunsGivenFunctionInPlace t_CF &&_f) { _f(); } };
void a01() { int *l = nullptr; auto c = [&] { l = &t_V; l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // C nothing throws between
void a02() { int *l = nullptr; auto c = [&] { l = &t_V; fg_No(); l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // C what it calls doesn't throw
void a03() { int *l = nullptr; auto c = [&]() noexcept { l = &t_V; fg_May(); l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // C the closure doesn't throw
void a04() { int *l = nullptr; auto c = [&] { try { l = &t_V; fg_May(); } catch (...) { } l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // C caught in it, then overwritten
void a05() { int *l = nullptr; auto c = [&] { try { l = &t_V; fg_May(); } catch (int) { } l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W not everything is caught in it
// CHECK-MESSAGES: :[[@LINE-1]]:142: warning: a pointer to thread-local data is stored in the variable 'g_p'{{.*}}
void a06() { int *l = nullptr; auto c = [&] { try { l = &t_V; fg_May(); } catch (...) { throw; } l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W thrown on
// CHECK-MESSAGES: :[[@LINE-1]]:149: warning: a pointer to thread-local data is stored in the variable 'g_p'{{.*}}
void a07() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { c(); g_p = l; } catch (...) { } } // C it returned
void a08() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { c(); } catch (...) { l = nullptr; } g_p = l; } // C the handler gives it another
void a09() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { c(); } catch (...) { g_p = l; } } // W in the handler
// CHECK-MESSAGES: :[[@LINE-1]]:116: warning: a pointer to thread-local data is stored in the variable 'g_p'{{.*}}
void a10() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = &g_V; fg_May(); l = nullptr; }; try { c(); } catch (...) { g_p = l; } } // W the first of two
// CHECK-MESSAGES: :[[@LINE-1]]:136: warning: a pointer to thread-local data is stored in the variable 'g_p'{{.*}}
void a11() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { try { c(); } catch (int) { } } catch (...) { } g_p = l; } // W an outer handler
// CHECK-MESSAGES: :[[@LINE-1]]:142: warning: a pointer to thread-local data is stored in the variable 'g_p'{{.*}}
void a12() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; auto d = [&] { c(); l = nullptr; }; auto e = [&] { try { d(); } catch (...) { } }; e(); g_p = l; } // W three deep
// CHECK-MESSAGES: :[[@LINE-1]]:177: warning: a pointer to thread-local data is stored in the variable 'g_p'{{.*}}
void a13() { int *l = nullptr; auto c = [&] { l = &t_V; if (fg_B()) throw 1; l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W a throw
// CHECK-MESSAGES: :[[@LINE-1]]:129: warning: a pointer to thread-local data is stored in the variable 'g_p'{{.*}}
void a14() { int *l = nullptr; auto c = [&] { l = &g_V; fg_May(); l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // C not thread-local
void b01() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; try { c(); } catch (...) { } g_p = l; } // W thrown by fg_May: l has it
// CHECK-MESSAGES: :[[@LINE-1]]:118: warning: a pointer to thread-local data is stored in the variable 'g_p'{{.*}}
void b02() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; c(); g_p = l; } // C returns only when it is null
void b03() { int *l = nullptr; try { CRunner().f_Run([&] { l = &t_V; fg_May(); l = nullptr; }); } catch (...) { } g_p = l; } // W a declared runner
// CHECK-MESSAGES: :[[@LINE-1]]:121: warning: a pointer to thread-local data is stored in the variable 'g_p'{{.*}}
void b04() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; auto d = [&] { c(); }; try { d(); } catch (...) { } g_p = l; } // W two deep
// CHECK-MESSAGES: :[[@LINE-1]]:141: warning: a pointer to thread-local data is stored in the variable 'g_p'{{.*}}
void b05() { int *l = nullptr; auto c = [&] { l = &t_V; fg_May(); l = nullptr; }; auto d = [&] { try { c(); } catch (...) { } }; d(); g_p = l; } // W caught in the outer closure
// CHECK-MESSAGES: :[[@LINE-1]]:141: warning: a pointer to thread-local data is stored in the variable 'g_p'{{.*}}
