// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -nostdinc++ -I %S/Inputs

// A store inside a `try` of a closure is made on some ways only (R174 c): what the pointer held before stays beside it,
// as without a closure.
struct CDa { int m_n; };
thread_local CDa t_Da;
CDa g_Da;
CDa *g_pDa;
void fg_Any();
void fg_InClosure() { CDa *p = &t_Da; auto l = [&] { try { fg_Any(); p = &g_Da; } catch (...) {} }; l(); g_pDa = p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:114: warning: a pointer to thread-local data is stored in the variable 'g_pDa'{{.*}}
void fg_Direct() { CDa *p = &t_Da; try { fg_Any(); p = &g_Da; } catch (...) {} g_pDa = p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:88: warning: a pointer to thread-local data is stored in the variable 'g_pDa'{{.*}}
void fg_Before() { CDa *p = &g_Da; auto l = [&] { try { p = &t_Da; fg_Any(); p = &g_Da; } catch (...) {} }; l(); g_pDa = p; } // W stored before it threw
// CHECK-MESSAGES: :[[@LINE-1]]:122: warning: a pointer to thread-local data is stored in the variable 'g_pDa'{{.*}}
void fg_NoTry() { CDa *p = &t_Da; auto l = [&] { fg_Any(); p = &g_Da; }; l(); g_pDa = p; } // C stored each time it returns
