// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Assignment 27, F1 on the first rule (DMibStaticStorage; CONTRACTS.md §2.5.0 "A cast that removes const forms a
// view"): a cast that removes const from a pointer or reference to a slot type is a FORMATION of a non-const view where
// it is written: of the declaration its operand names, judged where the view is used; of what it can't be told to name,
// Unfollowed at the cast when the translation unit has a declaration annotated so of that type.
#include "malterlib-actor-phase.h"

typedef char const *TV;
inline constexpr char gc_C = 'x';
DMibStaticStorage TV g_p = &gc_C;
TV g_q = &gc_C;
bool fg_B();
void fg_Nop();
void fg_Take(TV *_p);
TV const *fg_ConstSlot();
struct CS { DMibStaticStorage TV m_p = &gc_C; TV m_q = &gc_C; };

// Made const through a spelling the lowering normalizes, kept in a local pointer to const, made writable by a cast.
void f_Conditional(char const *_pLocal) { TV const *pc = fg_B() ? &g_p : nullptr; *const_cast<TV *>(pc) = _pLocal; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:84: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void f_Comma(char const *_pLocal) { TV const *pc = (fg_Nop(), &g_p); *const_cast<TV *>(pc) = _pLocal; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:71: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void f_StaticCast(char const *_pLocal) { TV const *pc = static_cast<TV *>(&g_p); *const_cast<TV *>(pc) = _pLocal; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:83: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void f_Addressof(char const *_pLocal) { TV const *pc = __builtin_addressof(g_p); *const_cast<TV *>(pc) = _pLocal; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:83: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void f_Member(CS &_s, char const *_pLocal) { TV const *pc = (fg_Nop(), &_s.m_p); *const_cast<TV *>(pc) = _pLocal; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:83: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void f_CStyle(char const *_pLocal) { TV const *pc = (fg_Nop(), &g_p); *(TV *)pc = _pLocal; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:72: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// The direct forms, which neither engine reported before (gains).
void f_Direct(char const *_pLocal) { TV const *pc = &g_p; *const_cast<TV *>(pc) = _pLocal; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void f_DirectReference(char const *_pLocal) { TV const &r = g_p; const_cast<TV &>(r) = _pLocal; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:88: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void f_CallResult(char const *_pLocal) { *const_cast<TV *>(fg_ConstSlot()) = _pLocal; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// In one expression: of the declaration the operand names, judged where the view is used.
void f_OneExpressionGiven() { fg_Take(const_cast<TV *>(static_cast<TV const *>((fg_Nop(), &g_p)))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void f_OneExpressionKept(char const *_pLocal) { TV *p = const_cast<TV *>(static_cast<TV const *>(&g_p)); *p = _pLocal; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void f_OneExpressionRead() { g_q = *const_cast<TV *>(static_cast<TV const *>(&g_p)); } // C
// A const view never cast back stays one; a cast to a type no annotated declaration has is nothing.
void f_ConstOnly() { TV const *pc = &g_p; g_q = *pc; } // C
void f_OtherType(int const *_p) { *const_cast<int *>(_p) = 1; } // C
void f_Chars(char const *_p) { *const_cast<char *>(_p) = 'y'; } // C
