// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=DEF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OLD %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: old}}" -- -I %S/Inputs

// Fix list 22 (reviews/audit-static-5 F1; SOLVER.md "Side branch: lent virtual callees; const call operators'
// captures"): a by-copy capture of a lambda whose call operator is const isn't const (the closure isn't), so a write
// through its address with a cast that removes const changes it. Its credit (CVerification::captureProven) holds in
// the closure's own root only when nothing there lets its address leave (a naming other than a load, a store, a
// comparison or a truth test: AddressLeaves), as the `mutable` path asks of every naming, or when the member is itself
// const (a copy of a const local). W: wrong code; C: correct code; FP: correct code the default reports.
#include "malterlib-actor-phase.h"
#include "malterlib-cast-away-const.h"
typedef int const *TV;
inline constexpr int gc_X = 1;
void fg_Need(DMibStaticStorage TV _p);
TV fg_Unknown();
TV const *fg_Ptr();
void fg_StashC(TV const *_p);
void fg_StashCR(TV const &_r);
void fg_StashCC(DMibCastsAwayConst TV const *_p);
void fg_WriteStashed(TV _v);
template <typename F> void fg_Later(F &&_f) { (void)_f; }
TV const *g_pc;
void f1a() { TV p = &gc_X; auto a = [p] { fg_StashC(&p); fg_WriteStashed(fg_Unknown()); fg_Need(p); }; a(); } // W: an undeclared callee
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:97: warning: '_p' is declared to point to what has static storage duratio{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:97: warning: '_p' is declared to point to what has static storage duratio{{.*}}
void f1b() { TV p = &gc_X; auto a = [p] { fg_StashCC(&p); fg_WriteStashed(fg_Unknown()); fg_Need(p); }; a(); } // W: DMibCastsAwayConst
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:98: warning: '_p' is declared to point to what has static storage duratio{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:98: warning: '_p' is declared to point to what has static storage duratio{{.*}}
void f1c() { TV p = &gc_X; fg_Later([p] { fg_StashCC(&p); fg_WriteStashed(fg_Unknown()); fg_Need(p); }); } // W: the closure leaves
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:98: warning: '_p' is declared to point to what has static storage duratio{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:98: warning: '_p' is declared to point to what has static storage duratio{{.*}}
void f1d() { TV p = &gc_X; auto a = [p] { fg_StashCR(p); fg_WriteStashed(fg_Unknown()); fg_Need(p); }; a(); } // W: by reference to const (old: missed)
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:97: warning: '_p' is declared to point to what has static storage duratio{{.*}}
void f1e() { TV p = &gc_X; auto a = [p](bool _b) { if (_b) fg_StashC(&p); else fg_Need(p); }; a(true); fg_WriteStashed(fg_Unknown()); a(false); } // W: stashed in one call, read in the next
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:88: warning: '_p' is declared to point to what has static storage duratio{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:88: warning: '_p' is declared to point to what has static storage duratio{{.*}}
void f1f() { TV p = &gc_X; auto a = [p](bool _b) { if (_b) g_pc = &p; else fg_Need(p); }; a(true); *const_cast<TV *>(g_pc) = fg_Unknown(); a(false); } // W: stored in a global
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:84: warning: '_p' is declared to point to what has static storage duratio{{.*}}
// CHECK-MESSAGES-DEF: :[[@LINE-2]]:101: warning: '_p' is declared to point to what has static storage duratio{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-3]]:84: warning: '_p' is declared to point to what has static storage duratio{{.*}}
void f1g() { TV p = &gc_X; auto a = [p] { const_cast<TV &>(p) = fg_Unknown(); fg_Need(p); }; a(); } // W: a cast of the capture itself
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:87: warning: '_p' is declared to point to what has static storage duratio{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:87: warning: '_p' is declared to point to what has static storage duratio{{.*}}
void f2a() { TV p = &gc_X; auto a = [p] { (void)(&p == fg_Ptr()); fg_Need(p); }; a(); } // C: the address only compared
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:75: warning: '_p' is declared to point to what has static storage duratio{{.*}}
void f2b() { TV p = &gc_X; auto a = [p] { if (&p) fg_Need(p); }; a(); } // C: the address only tested
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:59: warning: '_p' is declared to point to what has static storage duratio{{.*}}
void f2c() { TV const p = &gc_X; auto a = [p] { fg_StashC(&p); fg_WriteStashed(fg_Unknown()); fg_Need(p); }; a(); } // C: a const local's copy is const
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:103: warning: '_p' is declared to point to what has static storage duratio{{.*}}
void f2d() { TV p = &gc_X; auto a = [p] { fg_Need(p); }; a(); } // C: only read
void f2e() { TV p = &gc_X; auto a = [p] { fg_StashCR(p); fg_Need(p); }; a(); } // FP: by reference to const, nothing written
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:66: warning: '_p' is declared to point to what has static storage duratio{{.*}}
void f3a() { TV p = &gc_X; auto a = [p]() mutable { fg_StashC(&p); fg_WriteStashed(fg_Unknown()); fg_Need(p); }; a(); } // W: mutable (control)
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:107: warning: '_p' is declared to point to what has static storage duratio{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:107: warning: '_p' is declared to point to what has static storage duratio{{.*}}
void f3b() { TV p = &gc_X; fg_StashC(&p); fg_WriteStashed(fg_Unknown()); fg_Need(p); } // W: a local (control)
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:82: warning: '_p' is declared to point to what has static storage duratio{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:82: warning: '_p' is declared to point to what has static storage duratio{{.*}}

// Assignment 49 item 1: a glvalue conditional of the capture moves its place into a register; the address leaves only
// where that register goes other than to a load (AddressLeaves).
bool fg_B();
void f4a() { TV p = &gc_X; auto a = [p] { fg_Need(fg_B() ? p : p); }; a(); } // C: a conditional of the capture, read
void f4b() { TV p = &gc_X; auto a = [p] { fg_Need(p ? p : p); }; a(); } // C: its condition the capture too
void f4c() { TV p = &gc_X; auto a = [p] { TV d = fg_B() ? p : p; fg_Need(d); }; a(); } // C: through a local
void f4d() { TV p = &gc_X; int l = 0; auto a = [p, &l] { fg_Need(fg_B() ? p : &l); }; a(); } // W: a local's address in one arm
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:66: warning: '_p' is declared to point to what has static storage duratio{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:66: warning: '_p' is declared to point to what has static storage duratio{{.*}}
void f4e() { TV p = &gc_X; auto a = [p] { fg_StashC(&(fg_B() ? p : p)); fg_WriteStashed(fg_Unknown()); fg_Need(p); }; a(); } // W: the conditional's address leaves
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:112: warning: '_p' is declared to point to what has static storage duratio{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:112: warning: '_p' is declared to point to what has static storage duratio{{.*}}
void f4f() { TV p = &gc_X; auto a = [p] { const_cast<TV &>(fg_B() ? p : p) = fg_Unknown(); fg_Need(p); }; a(); } // W: written through a cast of the conditional
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:100: warning: '_p' is declared to point to what has static storage duratio{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:100: warning: '_p' is declared to point to what has static storage duratio{{.*}}
