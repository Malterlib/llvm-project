// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OLD %s malterlib-actor-phase,malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: old}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=NEW %s malterlib-actor-phase,malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.NewEngineRules: 'DMibStaticStorage;DMibActorEntriesOf;DMibReturnsPart;DMibReturnsThreadLocal;DMibSetInConstructor'}}" -- -I %S/Inputs

// Assignment 41, the members that never change (CONTRACTS.md §2.1, §2.2; SOLVER.md §9j): list A's A5: a view of the
// member held in a local, design (b): a local reference bound to the member and a pointer local written only by its
// initializer (the locals malterlib-cast-away-const's peeling follows: castAwayConstPeelsLocal) are followed, a read
// through one is a read of the member and a write a change reported at the write; any other local holding a view of it
// (re-pointed, its address taken, captured by reference, a by-copy or init capture of a lambda called in place) leaves
// where the view is formed. SOLVER.md §9j has the table.
#include "malterlib-concurrency.h"
using NMib::fg_Move;
inline int g_I;
inline int *g_pI;
inline int **g_ppI;
inline int const *g_pcI;
int fg_Read(int const &);
int fg_ReadP(int const *);
void fg_Change(int &);
void fg_ChangeP(int *);
int fg_Value(int);
int fg_ValueP(int *);
template <typename F> void fg_Later(F _f);
template <typename F> void fg_Now(F &&_f) { _f(); }
TCFuture<int> fg_Wait();
bool fg_Cond();
struct CActorV : CActor
{
	DMibSetInConstructor int m_Set = 0;
	int m_Other = 0;
	// read through / written through
	void f_r_read() { int &r = m_Set; g_I = r; } // C
	void f_r_write() { int &r = m_Set; r = 3; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:37: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:37: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_p_read() { int *p = &m_Set; g_I = *p; } // C
	void f_p_write() { int *p = &m_Set; *p = 3; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:38: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:38: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_r_compound() { int &r = m_Set; r += 3; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:40: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:40: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_p_increment() { int *p = &m_Set; ++*p; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:42: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:42: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	// reassigned (a pointer re-pointed; a reference rebound is impossible)
	void f_p_repoint_read() { int *p = &m_Set; p = &m_Other; *p = 3; } // C
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:28: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_p_repoint_before() { int *p = &m_Other; p = &m_Set; *p = 3; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:61: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:49: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_p_repoint_after_write() { int *p = &m_Set; *p = 3; p = &m_Other; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:52: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:35: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_p_repoint_cond() { int *p = &m_Other; if (fg_Cond()) p = &m_Set; g_I = *p; } // C
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:62: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_p_repoint_cond_write() { int *p = &m_Other; if (fg_Cond()) p = &m_Set; *p = 3; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:80: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:68: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	// address taken of the local
	void f_r_address_read() { int &r = m_Set; int *q = &r; g_I = *q; } // C
	void f_r_address_write() { int &r = m_Set; int *q = &r; *q = 3; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:58: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:58: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_p_address_read() { int *p = &m_Set; int **pp = &p; g_I = **pp; } // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:56: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:28: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_p_address_write() { int *p = &m_Set; int **pp = &p; **pp = 3; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:57: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:29: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_p_address_kept() { int *p = &m_Set; g_ppI = &p; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:53: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:28: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	// captured by reference / by copy, by a lambda called in place and one that leaves
	void f_r_capref_inplace_read() { int &r = m_Set; [&] { g_I = r; }(); } // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:51: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_r_capref_inplace_write() { int &r = m_Set; [&] { r = 3; }(); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:52: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:58: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_r_capref_leaves_read() { int &r = m_Set; fg_Later([&] { g_I = r; }); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:59: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:60: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_r_capcopy_inplace_read() { int &r = m_Set; [r] { g_I = r; }(); } // C
	void f_r_capcopy_leaves_read() { int &r = m_Set; fg_Later([r] { g_I = r; }); } // C
	void f_p_capref_inplace_read() { int *p = &m_Set; [&] { g_I = *p; }(); } // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:52: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:35: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_p_capref_inplace_write() { int *p = &m_Set; [&] { *p = 3; }(); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:53: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:36: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_p_capref_leaves_read() { int *p = &m_Set; fg_Later([&] { g_I = *p; }); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:60: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:34: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_p_capcopy_inplace_read() { int *p = &m_Set; [p] { g_I = *p; }(); } // C
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:54: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_p_capcopy_inplace_write() { int *p = &m_Set; [p] { *p = 3; }(); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:60: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:55: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_p_capcopy_leaves_read() { int *p = &m_Set; fg_Later([p] { g_I = *p; }); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:61: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:62: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_r_capinit_ref_read() { int &r = m_Set; [&q = r] { g_I = q; }(); } // C
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:54: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_r_capinit_ref_write() { int &r = m_Set; [&q = r] { q = 3; }(); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:60: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:55: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	// passed to a parameter by reference to const, non-const, by value
	void f_r_param_const() { int &r = m_Set; g_I = fg_Read(r); } // C
	void f_r_param_nonconst() { int &r = m_Set; fg_Change(r); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:46: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:46: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_r_param_value() { int &r = m_Set; g_I = fg_Value(r); } // C
	void f_p_param_const() { int *p = &m_Set; g_I = fg_ReadP(p); } // C
	void f_p_param_nonconst() { int *p = &m_Set; fg_ChangeP(p); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:47: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:47: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_p_param_deref_value() { int *p = &m_Set; g_I = fg_Value(*p); } // C
	void f_p_param_deref_nonconst() { int *p = &m_Set; fg_Change(*p); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:53: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:53: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	// stored on
	void f_p_stored_global() { int *p = &m_Set; g_pI = p; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:46: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:46: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_p_stored_const_global() { int *p = &m_Set; g_pcI = p; } // C
	void f_p_copied_local_read() { int *p = &m_Set; int *q = p; g_I = *q; } // C
	void f_p_copied_local_write() { int *p = &m_Set; int *q = p; *q = 3; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:63: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:63: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_r_rebound_local_write() { int &r = m_Set; int &s = r; s = 3; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:63: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:63: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_p_returned() { int *p = &m_Set; g_pI = [&] { return p; }(); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:48: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:24: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	// in a loop, in a conditional
	void f_r_loop_read() { int &r = m_Set; for (int i = 0; i < 3; ++i) g_I += r; } // C
	void f_r_loop_write() { int &r = m_Set; for (int i = 0; i < 3; ++i) r = i; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:70: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:70: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_p_loop_read() { int *p = &m_Set; for (int i = 0; i < 3; ++i) g_I += *p; } // C
	void f_p_loop_write() { int *p = &m_Set; for (int i = 0; i < 3; ++i) *p = i; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:71: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:71: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_p_loop_made() { for (int i = 0; i < 3; ++i) { int *p = &m_Set; g_I += *p; } } // C
	void f_r_cond_read() { if (fg_Cond()) { int &r = m_Set; g_I = r; } } // C
	void f_r_cond_write() { if (fg_Cond()) { int &r = m_Set; r = 3; } } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:59: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:59: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_r_condexpr_read() { int &r = fg_Cond() ? m_Set : m_Other; g_I = r; } // C
	void f_r_condexpr_write() { int &r = fg_Cond() ? m_Set : m_Other; r = 3; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:68: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:68: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_p_condexpr_read() { int *p = fg_Cond() ? &m_Set : &m_Other; g_I = *p; } // C
	void f_p_condexpr_write() { int *p = fg_Cond() ? &m_Set : &m_Other; *p = 3; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:70: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:70: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	// a coroutine: across a suspension
	TCFuture<int> f_r_coro_read() { int &r = m_Set; co_await fg_Wait(); co_return r; } // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:70: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:70: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	TCFuture<int> f_r_coro_write() { int &r = m_Set; co_await fg_Wait(); r = 3; co_return 0; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:71: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:71: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	TCFuture<int> f_p_coro_write() { int *p = &m_Set; co_await fg_Wait(); *p = 3; co_return 0; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:72: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:72: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	// made in a constructor (writes allowed there) and used in a lambda that runs later
	CActorV() { int &r = m_Set; r = 1; } // C
	CActorV(int) { int *p = &m_Set; *p = 1; } // C
	CActorV(char) { int &r = m_Set; fg_Later([&r] { r = 2; }); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:43: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:45: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	CActorV(short) { int *p = &m_Set; fg_Later([p] { *p = 2; }); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:45: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:46: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	CActorV(long) { int *p = &m_Set; fg_Later([p] { g_I = *p; }); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:44: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:45: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	CActorV(float) { int &r = m_Set; [&] { r = 2; }(); } // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:35: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	CActorV(double) { int *p = &m_Set; fg_Now([p] { *p = 2; }); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:44: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:45: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
};
