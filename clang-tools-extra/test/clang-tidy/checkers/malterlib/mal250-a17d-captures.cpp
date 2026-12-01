// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Assignment 17d, item 4 (the third engine audit): a by-reference capture of the annotated declaration itself by a
// closure that leaves is followed: its own root judges a write through it (a sink) and a view of it handed on (a
// leaving). A view captured by value, by an init-capture, or through a reference leaves where it is captured.
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
// A by-reference capture of the annotated declaration itself by a closure that leaves is followed: its own root
// judges what it does with it. A view captured by value, by an init-capture, or through a reference leaves.
inline constexpr int gc_X = 1;
int g_Y;
void fg_Need(DMibStaticStorage int const *_p);
void fg_Keep(NMib::NFunction::TCFunction<void ()> &&_f);
void fg_KeepGet(NMib::NFunction::TCFunction<int const **()> &&_f);
void fg_TakePP(int const **_pp);
void r1() { DMibStaticStorage int const *p = &gc_X; fg_Keep([&] { fg_Need(p); }); } // W only reads, but kept by a function object (17e)
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: 'p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wher{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:62: warning: 'p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wher{{.*}}
void r2() { DMibStaticStorage int const *p = &gc_X; fg_Keep([&p] { p = &gc_X; }); } // W writes what is static, but kept (17e)
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: 'p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wher{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:63: warning: 'p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wher{{.*}}
void r3() { DMibStaticStorage int const *p = &gc_X; fg_Keep([&] { int Local = 0; p = &Local; }); } // W writes a local's address
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: 'p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wher{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:62: warning: 'p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wher{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:86: warning: 'p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may {{.*}}
void r4() { DMibStaticStorage int const *p = &gc_X; fg_Keep([&] { fg_TakePP(&p); }); } // W hands &p on
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: 'p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wher{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:62: warning: 'p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wher{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:77: warning: 'p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wher{{.*}}
void r5() { DMibStaticStorage int const *p = &gc_X; fg_KeepGet([&] { return &p; }); } // W returns a pointer to it
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: 'p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wher{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:65: warning: 'p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wher{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:77: warning: 'p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wher{{.*}}
void r6() { DMibStaticStorage int const *p = &gc_X; auto pp = &p; fg_Keep([pp] { *pp = &g_Y; }); } // W a view by value
// CHECK-MESSAGES: :[[@LINE-1]]:75: warning: 'p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wher{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:76: warning: 'p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wher{{.*}}
void r7() { DMibStaticStorage int const *p = &gc_X; fg_Keep([&r = p] { r = &g_Y; }); } // W an init-capture by reference
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: 'p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wher{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:67: warning: 'p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wher{{.*}}
void r8() { DMibStaticStorage int const *p = &gc_X; int const *&r = *&p; fg_Keep([&r] { r = &g_Y; }); } // W through a reference
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: 'p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wher{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:84: warning: 'p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wher{{.*}}
void r9(int const *_pF) { DMibStaticStorage int const *p = &gc_X; auto l = [&] { p = _pF; }; l(); } // W reported once, in the closure
// CHECK-MESSAGES: :[[@LINE-1]]:76: warning: 'p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wher{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:77: warning: 'p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wher{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:86: warning: 'p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may {{.*}}
// CHECK-MESSAGES: :[[@LINE-4]]:94: warning: 'p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wher{{.*}}
void r10() { DMibStaticStorage int const *p = &gc_X; auto l = [&] { fg_Need(p); }; l(); fg_Need(p); } // W (17f: a closure that leaves is reported where it is made, with what it captures by reference)
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: 'p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wher{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:64: warning: 'p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wher{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:84: warning: 'p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wher{{.*}}
void r11(int const *_pF) { DMibStaticStorage int const *p = &gc_X; fg_Keep([&] { [&] { p = _pF; }(); }); } // W nested, in place
// CHECK-MESSAGES: :[[@LINE-1]]:76: warning: 'p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wher{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:77: warning: 'p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wher{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:92: warning: 'p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may {{.*}}
void r12(int const *_pF) { DMibStaticStorage int const *p = &gc_X; fg_Keep([&] { fg_Keep([&] { p = _pF; }); }); } // W nested, leaving
// CHECK-MESSAGES: :[[@LINE-1]]:76: warning: 'p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wher{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:77: warning: 'p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wher{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:90: warning: 'p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wher{{.*}}
// CHECK-MESSAGES: :[[@LINE-4]]:91: warning: 'p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wher{{.*}}
// CHECK-MESSAGES: :[[@LINE-5]]:100: warning: 'p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may {{.*}}
void r13() { DMibStaticStorage int const *p = &gc_X; fg_Keep([&] { fg_Keep([&] { fg_Need(p); }); }); } // W nested, only reads, but kept (17e)
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: 'p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wher{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:63: warning: 'p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wher{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:76: warning: 'p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wher{{.*}}
// CHECK-MESSAGES: :[[@LINE-4]]:77: warning: 'p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wher{{.*}}
void r14() { DMibStaticStorage int const *p = &gc_X; fg_Keep([&p] { thread_local int t_X; p = &t_X; }); } // W a thread-local's address
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: 'p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wher{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:64: warning: 'p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wher{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:95: warning: 'p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may {{.*}}
DMibStaticStorage int const *g_p = nullptr;
void r15(int const *_pF) { int const **const pp = &g_p; fg_Keep([&] { *pp = _pF; }); } // W a const holder of a view, captured
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void r16(int const *_pF) { int const **pp = &g_p; fg_Keep([&] { *pp = _pF; }); } // W a holder of a view, captured
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:60: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
NMib::NConcurrency::TCFuture<int> r17(DMibStaticStorage int const *_p) { fg_Keep([&] { fg_Need(_p); }); co_return 0; } // W a coroutine's parameter, only read, but kept (17e)
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:83: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
NMib::NConcurrency::TCFuture<int> r18(DMibStaticStorage int const *_p, int const *_pF) { fg_Keep([&] { _p = _pF; }); co_return 0; } // W written in the closure
// CHECK-MESSAGES: :[[@LINE-1]]:98: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:99: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:109: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
// Known duplicates (17e): a view captured by copy, by an init-capture or through a reference leaves where it is
// captured, and the closure carries it again where it is called.
void r19() { int const **pp = &g_p; auto l = [pp] { (void)pp; }; l(); } // W at the capture; the call is a known duplicate
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:47: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:66: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void r20(int const *_pF) { auto l = [&r = g_p](int const *q) { r = q; }; l(_pF); } // W at the capture; the call is a known duplicate
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:43: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:74: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
