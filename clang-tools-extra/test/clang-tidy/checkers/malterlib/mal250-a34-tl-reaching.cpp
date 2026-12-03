// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=NEW %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.Engine: new}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OLD %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.Engine: old}}" -- -I %S/Inputs


// Fix list 1 of Assignment 34, item 1 (CONTRACTS.md §2.8, after the first audit of this rule): a local at a `return` of
// a list-D function is proven by the stores that REACH the return, in a local the old engine tracks (its address never
// taken, no closure made with it or lambda called in place using it, no local reference bound to it, also after the
// return); a way without a store, a back edge, a `goto` bringing an unproven store, and an exceptional way (judged by
// every store of the local) are reported, as the old engine has them. Both engines pinned. Differences, each of a
// named kind: fg_ConstAfter (new only: a local given to a reference-to-const parameter is taken by the new engine's
// pass), fg_EhS (old only: a lambda called in place whose only use of the local is a discarded read, which the
// lowering keeps no instruction of; correct code).
#include "malterlib-actor-phase.h"
struct CPlain { int m_V; };
thread_local CPlain t_X;
CPlain g_Shared;
void fg_Take(CPlain *&_p);
void fg_TakeConst(CPlain *const &_p);
void fg_Throw();
DMibReturnsThreadLocal CPlain *fg_Before(bool _b) { CPlain *p = &g_Shared; p = &t_X; if (_b) return p; return nullptr; } // C store before, killed
DMibReturnsThreadLocal CPlain *fg_After(bool _b) { CPlain *p = &t_X; if (_b) return p; p = &g_Shared; return nullptr; } // C store after the return
DMibReturnsThreadLocal CPlain *fg_Branch(bool _b) { CPlain *p = &t_X; if (_b) p = &g_Shared; return p; } // W in a branch
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:101: warning: 'fg_Branch' is declared to return thread-local data of the thread that calls it (DMibReturnsThreadLo{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:101: warning: 'fg_Branch' is declared to return thread-local data of the thread that calls it (DMibReturnsThreadLo{{.*}}
DMibReturnsThreadLocal CPlain *fg_BranchKill(bool _b) { CPlain *p = &t_X; if (_b) p = &g_Shared; p = &t_X; return p; } // C killed after the join
DMibReturnsThreadLocal CPlain *fg_LoopBefore(int _n) { CPlain *p = &g_Shared; for (int i = 0; i < _n; ++i) p = &t_X; return p; } // W loop may not run
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:125: warning: 'fg_LoopBefore' is declared to return thread-local data of the thread that calls it (DMibReturnsThre{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:125: warning: 'fg_LoopBefore' is declared to return thread-local data of the thread that calls it (DMibReturnsThre{{.*}}
DMibReturnsThreadLocal CPlain *fg_LoopAfter(int _n) { CPlain *p = &t_X; for (int i = 0; i < _n; ++i) { if (i == 3) return p; p = &g_Shared; } return nullptr; } // W back edge
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:123: warning: 'fg_LoopAfter' is declared to return thread-local data of the thread that calls it (DMibReturnsThrea{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:123: warning: 'fg_LoopAfter' is declared to return thread-local data of the thread that calls it (DMibReturnsThrea{{.*}}
DMibReturnsThreadLocal CPlain *fg_LoopAfter2(int _n) { for (int i = 0; i < _n; ++i) { CPlain *p = &t_X; if (i == 3) return p; p = &g_Shared; } return nullptr; } // C declared in the loop
DMibReturnsThreadLocal CPlain *fg_Goto(bool _b) { CPlain *p = &t_X; if (_b) goto L; p = &g_Shared; L: return p; } // W goto
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:110: warning: 'fg_Goto' is declared to return thread-local data of the thread that calls it (DMibReturnsThreadLoca{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:110: warning: 'fg_Goto' is declared to return thread-local data of the thread that calls it (DMibReturnsThreadLoca{{.*}}
DMibReturnsThreadLocal CPlain *fg_GotoBack(int _n) { CPlain *p = &t_X; L: if (_n-- > 0) return p; p = &g_Shared; goto L; } // W goto back
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:96: warning: 'fg_GotoBack' is declared to return thread-local data of the thread that calls it (DMibReturnsThread{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:96: warning: 'fg_GotoBack' is declared to return thread-local data of the thread that calls it (DMibReturnsThread{{.*}}
DMibReturnsThreadLocal CPlain *fg_Eh() { CPlain *p = &t_X; try { p = &g_Shared; fg_Throw(); p = &t_X; } catch (...) { return p; } return p; } // W exception path
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:126: warning: 'fg_Eh' is declared to return thread-local data of the thread that calls it (DMibReturnsThreadLocal){{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:126: warning: 'fg_Eh' is declared to return thread-local data of the thread that calls it (DMibReturnsThreadLocal){{.*}}
DMibReturnsThreadLocal CPlain *fg_EhOk() { CPlain *p = &g_Shared; try { p = &t_X; fg_Throw(); } catch (...) { return p; } return p; } // C exception path after the store
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:118: warning: 'fg_EhOk' is declared to return thread-local data of the thread that calls it (DMibReturnsThreadLoca{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:118: warning: 'fg_EhOk' is declared to return thread-local data of the thread that calls it (DMibReturnsThreadLoca{{.*}}
DMibReturnsThreadLocal CPlain *fg_AddrBefore(bool _b) { CPlain *p = &t_X; CPlain **pp = &p; (void)pp; if (_b) return p; return nullptr; } // W address taken before
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:118: warning: 'fg_AddrBefore' is declared to return thread-local data of the thread that calls it (DMibReturnsThre{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:118: warning: 'fg_AddrBefore' is declared to return thread-local data of the thread that calls it (DMibReturnsThre{{.*}}
DMibReturnsThreadLocal CPlain *fg_AddrAfter(bool _b) { CPlain *p = &t_X; if (_b) return p; CPlain **pp = &p; (void)pp; return nullptr; } // C? address taken after
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:89: warning: 'fg_AddrAfter' is declared to return thread-local data of the thread that calls it (DMibReturnsThrea{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:89: warning: 'fg_AddrAfter' is declared to return thread-local data of the thread that calls it (DMibReturnsThrea{{.*}}
DMibReturnsThreadLocal CPlain *fg_TakeAfter(bool _b) { CPlain *p = &t_X; if (_b) return p; fg_Take(p); return nullptr; } // C? given by reference after
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:89: warning: 'fg_TakeAfter' is declared to return thread-local data of the thread that calls it (DMibReturnsThrea{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:89: warning: 'fg_TakeAfter' is declared to return thread-local data of the thread that calls it (DMibReturnsThrea{{.*}}
DMibReturnsThreadLocal CPlain *fg_TakeBefore(bool _b) { CPlain *p = &t_X; fg_Take(p); if (_b) return p; return nullptr; } // W given by reference before
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:102: warning: 'fg_TakeBefore' is declared to return thread-local data of the thread that calls it (DMibReturnsThre{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:102: warning: 'fg_TakeBefore' is declared to return thread-local data of the thread that calls it (DMibReturnsThre{{.*}}
DMibReturnsThreadLocal CPlain *fg_ConstAfter(bool _b) { CPlain *p = &t_X; if (_b) return p; fg_TakeConst(p); return nullptr; } // C const reference
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:90: warning: 'fg_ConstAfter' is declared to return thread-local data of the thread that calls it (DMibReturnsThre{{.*}}
DMibReturnsThreadLocal CPlain *fg_Capture(bool _b) { CPlain *p = &t_X; if (_b) return p; [&] { p = &g_Shared; }(); return nullptr; } // C? captured after
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:87: warning: 'fg_Capture' is declared to return thread-local data of the thread that calls it (DMibReturnsThreadL{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:87: warning: 'fg_Capture' is declared to return thread-local data of the thread that calls it (DMibReturnsThreadL{{.*}}
DMibReturnsThreadLocal CPlain *fg_RefAlias(bool _b) { CPlain *p = &t_X; CPlain *&r = p; if (_b) return p; r = &g_Shared; return nullptr; } // C? reference alias store after
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:104: warning: 'fg_RefAlias' is declared to return thread-local data of the thread that calls it (DMibReturnsThread{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:104: warning: 'fg_RefAlias' is declared to return thread-local data of the thread that calls it (DMibReturnsThread{{.*}}
DMibReturnsThreadLocal CPlain *fg_RefAlias2(bool _b) { CPlain *p = &t_X; CPlain *&r = p; r = &g_Shared; return p; } // W reference alias store before
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:112: warning: 'fg_RefAlias2' is declared to return thread-local data of the thread that calls it (DMibReturnsThrea{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:112: warning: 'fg_RefAlias2' is declared to return thread-local data of the thread that calls it (DMibReturnsThrea{{.*}}
DMibReturnsThreadLocal CPlain *fg_Stepped(bool _b) { CPlain *p = &t_X; ++p; return p; } // W stepped
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:84: warning: 'fg_Stepped' is declared to return thread-local data of the thread that calls it (DMibReturnsThreadL{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:84: warning: 'fg_Stepped' is declared to return thread-local data of the thread that calls it (DMibReturnsThreadL{{.*}}
DMibReturnsThreadLocal CPlain *fg_Uninit(bool _b) { CPlain *p; if (_b) p = &t_X; return p; } // W? uninitialized on one way
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:89: warning: 'fg_Uninit' is declared to return thread-local data of the thread that calls it (DMibReturnsThreadLo{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:89: warning: 'fg_Uninit' is declared to return thread-local data of the thread that calls it (DMibReturnsThreadLo{{.*}}
DMibReturnsThreadLocal CPlain *fg_Two(bool _b) { CPlain *p = &t_X; CPlain *q = p; if (_b) return q; p = &g_Shared; return nullptr; } // C chain
DMibReturnsThreadLocal CPlain *fg_Two2(bool _b) { CPlain *p = &g_Shared; CPlain *q = p; p = &t_X; return q; } // W chain: q's value is the old p
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:106: warning: 'fg_Two2' is declared to return thread-local data of the thread that calls it (DMibReturnsThreadLoca{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:106: warning: 'fg_Two2' is declared to return thread-local data of the thread that calls it (DMibReturnsThreadLoca{{.*}}
DMibReturnsThreadLocal CPlain *fg_EhA() { CPlain *p = &t_X; try { fg_Throw(); } catch (...) { } return p; } // after a try that doesn't touch p
DMibReturnsThreadLocal CPlain *fg_EhB() { CPlain *p = &t_X; return p; try { fg_Throw(); } catch (...) { } } // before
DMibReturnsThreadLocal CPlain *fg_EhC() { CPlain *p = &t_X; try { fg_Throw(); } catch (...) { return p; } return nullptr; } // in the handler, p untouched
DMibReturnsThreadLocal CPlain *fg_EhD() { CPlain *p = &t_X; try { p = &t_X; fg_Throw(); } catch (...) { return p; } return nullptr; } // handler, stores in try all proven
DMibReturnsThreadLocal CPlain *fg_EhE() { CPlain *p = &t_X; try { fg_Throw(); } catch (...) { p = &g_Shared; } return p; } // store in handler
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:119: warning: 'fg_EhE' is declared to return thread-local data of the thread that calls it (DMibReturnsThreadLocal{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:119: warning: 'fg_EhE' is declared to return thread-local data of the thread that calls it (DMibReturnsThreadLocal{{.*}}
DMibReturnsThreadLocal CPlain *fg_EhF() { CPlain *p = &g_Shared; try { fg_Throw(); p = &t_X; } catch (...) { return nullptr; } return p; } // after try, normal path
DMibReturnsThreadLocal CPlain *fg_EhG() { CPlain *p = &g_Shared; try { p = &t_X; } catch (...) { return nullptr; } return p; } // nothing throws
DMibReturnsThreadLocal CPlain *fg_EhH(int n) { CPlain *p = &t_X; while (n--) { fg_Throw(); } return p; } // a loop without stores
DMibReturnsThreadLocal CPlain *fg_EhI(int n) { CPlain *p = &g_Shared; while (n--) { p = &t_X; } p = &t_X; return p; } // a loop, killed after
DMibReturnsThreadLocal CPlain *fg_EhJ(bool b) { CPlain *p = &t_X; if (b) goto L; L: return p; } // a goto, no store
DMibReturnsThreadLocal CPlain *fg_EhK(int n) { CPlain *p = &t_X; L: if (n-- > 0) goto L; return p; } // goto back, no store
DMibReturnsThreadLocal CPlain *fg_EhL(int n) { CPlain *p = &g_Shared; for (int i = 0; i < n; ++i) { p = &t_X; return p; } return nullptr; } // in a loop, store before use in the body
DMibReturnsThreadLocal CPlain *fg_EhM(int n) { CPlain *p = &t_X; for (int i = 0; i < n; ++i) { if (i) return p; p = &t_X; } return nullptr; } // back edge, all proven
DMibReturnsThreadLocal CPlain *fg_EhN(bool b) { CPlain *p = &t_X; switch (b) { case 0: p = &g_Shared; break; default: return p; } return nullptr; } // switch
DMibReturnsThreadLocal CPlain *fg_EhO(bool b) { CPlain *p = b ? &t_X : nullptr; return p; } // conditional init
DMibReturnsThreadLocal CPlain *fg_EhP(bool b) { CPlain *p = &t_X; CPlain *q = p; p = &g_Shared; return q; } // chain, source changed after
DMibReturnsThreadLocal CPlain *fg_EhQ(bool b) { CPlain *p = &t_X; { CPlain *&r = p; (void)r; } return p; } // a reference alias never written
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:103: warning: 'fg_EhQ' is declared to return thread-local data of the thread that calls it (DMibReturnsThreadLocal{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:103: warning: 'fg_EhQ' is declared to return thread-local data of the thread that calls it (DMibReturnsThreadLocal{{.*}}
DMibReturnsThreadLocal CPlain *fg_EhR(bool b) { CPlain *p = &t_X; auto f = [p] { return p; }; (void)f; return p; } // captured by copy
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:89: warning: a pointer to thread-local data is returned as a type that isn't a pointer to a thread-local type, so{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:89: warning: a pointer to thread-local data is returned as a type that isn't a pointer to a thread-local type, so{{.*}}
DMibReturnsThreadLocal CPlain *fg_EhS(bool b) { CPlain *p = &t_X; [&] { (void)p; }(); return p; } // captured by reference, only read
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:94: warning: 'fg_EhS' is declared to return thread-local data of the thread that calls it (DMibReturnsThreadLocal{{.*}}
