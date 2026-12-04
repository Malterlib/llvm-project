// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OLD %s malterlib-actor-phase,malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: old}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=NEW %s malterlib-actor-phase,malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.NewEngineRules: 'DMibStaticStorage;DMibActorEntriesOf;DMibReturnsPart;DMibReturnsThreadLocal;DMibSetInConstructor'}}" -- -I %S/Inputs

// Assignment 42, fix list 11 (reviews/audit-sixth-1, A-x1, A-x2), the members that never change (SOLVER.md §9j):
// (1) M as an xvalue through a cast to an rvalue reference (its a9.cpp, a10.cpp): every form that MOVES from it is
// reported by both engines; one only READ is correct code the old engine reports by the xvalue rule and the new engine
// reads (a named kind, A-x1); the fg_Move spelling, a call, stays reported by both (a shared false positive).
// (2) Code that never runs (its a6.cpp): a handler of a try that can't throw, after `return` or a [[noreturn]] call,
// `if (false)`, `false && ...`: the old engine reports, the new one doesn't (a named kind, A-x2); handlers of try
// bodies that CAN throw (a sample of its a7.cpp) are reported by both. // W wrong, // C correct code.
#include "malterlib-concurrency.h"
using NMib::fg_Move;
namespace NXvalue
{
inline int g_I;
template <typename T> struct TCVector { TCVector(); TCVector(TCVector const &); TCVector(TCVector &&); TCVector &operator = (TCVector &&); TCVector &operator = (TCVector const &); int f_Len() const; void f_Consume() &&; };
template <typename T> T &&fg_MyMove(T &_V) { return static_cast<T &&>(_V); }
template <typename T> T &&fg_Forward(T &_V) { return static_cast<T &&>(_V); }
void fg_Read(int const &);
void fg_ReadVec(TCVector<int> const &);
void fg_SinkValue(TCVector<int>);
void fg_SinkRvalue(TCVector<int> &&);
inline TCVector<int> g_Vec;
struct CActorM : CActor
{
	DMibSetInConstructor TCVector<int> m_Vec;
	DMibSetInConstructor int m_Set = 0;
	void f_cast_move_construct() { TCVector<int> v(static_cast<TCVector<int> &&>(m_Vec)); (void)v; } // W moved out
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:49: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:47: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_cast_move_init() { TCVector<int> v = static_cast<TCVector<int> &&>(m_Vec); (void)v; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:46: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:46: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_cast_move_assign() { g_Vec = static_cast<TCVector<int> &&>(m_Vec); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:38: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:30: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_cast_sink_value() { fg_SinkValue(static_cast<TCVector<int> &&>(m_Vec)); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:42: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:42: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_cast_sink_rvalue() { fg_SinkRvalue(static_cast<TCVector<int> &&>(m_Vec)); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:44: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:30: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_cstyle_sink_rvalue() { fg_SinkRvalue((TCVector<int> &&)m_Vec); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:46: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:32: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_cstyle_move_init() { TCVector<int> v = (TCVector<int> &&)m_Vec; (void)v; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:48: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:48: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_cast_consume() { static_cast<TCVector<int> &&>(m_Vec).f_Consume(); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:26: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:26: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_cast_const_param() { fg_ReadVec(static_cast<TCVector<int> &&>(m_Vec)); } // C (A-x1: only read)
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:41: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_cast_int_const() { fg_Read(static_cast<int &&>(m_Set)); } // C (only read)
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:36: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_cast_int_value() { g_I = static_cast<int &&>(m_Set); } // C (only read)
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:34: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_cast_len() { g_I = static_cast<TCVector<int> &&>(m_Vec).f_Len(); } // C (only read)
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:28: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_mymove_init() { TCVector<int> v = fg_MyMove(m_Vec); (void)v; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:43: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:43: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_mymove_const() { fg_ReadVec(fg_MyMove(m_Vec)); } // C (only read; a call: reported by both)
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:37: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:37: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_fgmove_const() { fg_ReadVec(fg_Move(m_Vec)); } // C (only read; a call: reported by both)
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:37: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:37: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_fgmove_len() { g_I = fg_Move(m_Vec).f_Len(); } // C (only read; a call: reported by both)
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:30: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:30: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_ref_then_cast() { auto &r = m_Vec; TCVector<int> v = static_cast<TCVector<int> &&>(r); (void)v; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:62: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:62: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_ref_then_move() { auto &r = m_Vec; TCVector<int> v = fg_Move(r); (void)v; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:62: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:62: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_ptr_then_cast() { auto *p = &m_Vec; TCVector<int> v = static_cast<TCVector<int> &&>(*p); (void)v; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:63: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:63: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_ptr_then_move() { auto *p = &m_Vec; TCVector<int> v = fg_Move(*p); (void)v; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:63: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:63: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_rangefor_move() { for (auto &x : m_Vec2) { int v = static_cast<int &&>(x); (void)v; } } // W (begin of a range that is not a declared owner, no const twin: a change)
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:40: warning: 'm_Vec2' is declared to change only while its object is made (DMibSetInConstructor), but i{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:40: warning: 'm_Vec2' is declared to change only while its object is made (DMibSetInConstructor), but i{{.*}}
	TCVector<int> m_Vec2Plain;
	struct CIt { int &operator * () const; bool operator != (CIt const &) const; CIt &operator ++ (); };
	struct CRange { CIt begin(); CIt end(); };
	DMibSetInConstructor CRange m_Vec2;
};

}
namespace NXvalueOn
{
inline int g_I2;
template <typename T> struct TCVector { TCVector(); TCVector(TCVector const &); TCVector(TCVector &&); TCVector &operator = (TCVector &&); TCVector &operator = (TCVector const &); int f_Len() const; };
inline TCVector<int> g_Vec;
template <typename U> void fg_Fwd(U &&_V) { g_Vec = static_cast<U &&>(_V); }
void fg_Over(TCVector<int> const &);
void fg_Over(TCVector<int> &&);
template <typename F> void fg_Later(F _f);
struct CActorZ : CActor
{
	DMibSetInConstructor TCVector<int> m_Vec;
	void f_rref_local_then_move() { auto &&r = static_cast<TCVector<int> &&>(m_Vec); TCVector<int> v = fg_Move(r); (void)v; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:45: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:101: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_rref_local_then_cast() { TCVector<int> &&r = static_cast<TCVector<int> &&>(m_Vec); g_Vec = static_cast<TCVector<int> &&>(r); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:54: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:92: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_rref_local_only_read() { TCVector<int> &&r = static_cast<TCVector<int> &&>(m_Vec); g_I2 = r.f_Len(); } // C (A-x1: only read)
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:54: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_rref_local_assign() { TCVector<int> &&r = static_cast<TCVector<int> &&>(m_Vec); r = TCVector<int>(); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:51: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:89: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_const_then_cast() { TCVector<int> const &r = static_cast<TCVector<int> &&>(m_Vec); const_cast<TCVector<int> &>(r) = TCVector<int>(); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:54: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:92: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_decltype_auto() { decltype(auto) r = static_cast<TCVector<int> &&>(m_Vec); g_Vec = fg_Move(r); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:46: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:92: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_forwarding() { fg_Fwd(static_cast<TCVector<int> &&>(m_Vec)); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:31: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:24: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_overload() { fg_Over(static_cast<TCVector<int> &&>(m_Vec)); } // W (the && overload)
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:30: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:22: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_conditional() { TCVector<int> v = g_I2 ? static_cast<TCVector<int> &&>(m_Vec) : static_cast<TCVector<int> &&>(g_Vec); (void)v; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:50: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:43: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_comma() { TCVector<int> v = (g_I2, static_cast<TCVector<int> &&>(m_Vec)); (void)v; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:44: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:37: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_lambda_return() { TCVector<int> v = [&]() -> TCVector<int> && { return static_cast<TCVector<int> &&>(m_Vec); }(); (void)v; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:80: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:45: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_captured_rref() { TCVector<int> &&r = static_cast<TCVector<int> &&>(m_Vec); fg_Later([&r] { g_Vec = fg_Move(r); }); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:47: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:96: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_init_capture_move() { fg_Later([v = static_cast<TCVector<int> &&>(m_Vec)] { (void)v; }); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:45: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:45: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	TCFuture<TCVector<int>> f_coreturn_cast() { co_return static_cast<TCVector<int> &&>(m_Vec); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:56: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:46: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	TCVector<int> f_return_cast() { return static_cast<TCVector<int> &&>(m_Vec); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:41: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:41: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	TCVector<int> &&f_return_rref() { return static_cast<TCVector<int> &&>(m_Vec); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:43: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:36: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_rref_ptr() { TCVector<int> &&r = static_cast<TCVector<int> &&>(m_Vec); TCVector<int> *p = &r; *p = TCVector<int>(); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:42: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:103: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
};

}
namespace NNeverRuns
{
inline int g_I;
inline int *g_pI;
void fg_MayThrow();
void fg_NoThrow() noexcept;
[[noreturn]] void fg_Abort();
TCFuture<int> fg_Wait();
struct CBox { int m_X = 0; void f_Set(int); };
struct CActorT : CActor
{
	DMibSetInConstructor int m_Set = 0;
	DMibSetInConstructor CBox m_Box;
	void f_catch_store_nothrow() { try { g_I = 1; } catch (...) { m_Set = 5; } } // C (never runs)
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:64: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_catch_store() { try { fg_MayThrow(); } catch (...) { m_Set = 5; } } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:62: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:62: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_catch_typed() { try { fg_MayThrow(); } catch (int _E) { m_Set = _E; } } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:65: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:65: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_catch_view() { try { fg_MayThrow(); } catch (...) { g_pI = &m_Set; } } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:61: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:61: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_catch_call() { try { fg_MayThrow(); } catch (...) { m_Box.f_Set(1); } } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:61: warning: 'm_Box' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:61: warning: 'm_Box' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_catch_noexcept_call() { try { fg_NoThrow(); } catch (...) { m_Set = 5; } } // C (never runs)
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:69: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_catch_throw() { try { throw 1; } catch (...) { m_Set = 5; } } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:56: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:56: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_catch_rethrow() { try { fg_MayThrow(); } catch (...) { m_Set = 5; throw; } } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:64: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:64: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_catch_nested() { try { try { fg_MayThrow(); } catch (int) { throw; } } catch (...) { m_Set = 6; } } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:94: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:94: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_after_abort() { fg_Abort(); m_Set = 1; } // C (never runs)
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:37: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_after_return() { return; m_Set = 1; } // C (never runs)
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:34: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_if_false() { if (false) m_Set = 1; } // C (never runs)
	void f_if_constexpr_false() { if constexpr (false) m_Set = 1; } // C discarded
	void f_while_false() { while (false) { m_Set = 1; } } // C (never runs)
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:41: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_after_loop() { for (;;) { if (g_I) break; } m_Set = 1; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:53: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:53: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_after_infinite() { for (;;) {} m_Set = 1; } // C (never runs)
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:40: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_switch_dead() { switch (g_I) { case 0: return; m_Set = 1; default: break; } } // C (never runs)
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:56: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_goto_skip() { goto skip; m_Set = 1; skip:; } // C (never runs)
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:34: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_label_jump() { if (g_I) goto in; return; in: m_Set = 1; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:54: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:54: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_short_circuit() { (void)(g_I && (m_Set = 1)); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:42: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:42: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_short_circuit_false() { (void)(false && (m_Set = 1)); } // C (never runs)
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:50: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_ternary_false() { (void)(false ? (m_Set = 1) : 0); } // C (never runs)
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:43: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	TCFuture<int> f_coro_catch() { try { co_await fg_Wait(); } catch (...) { m_Set = 1; } co_return 0; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:75: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:75: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	TCFuture<int> f_coro_catch_view() { try { co_await fg_Wait(); } catch (...) { g_pI = &m_Set; } co_return 0; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:80: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:80: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_lambda_catch() { [this] { try { fg_MayThrow(); } catch (...) { m_Set = 1; } }(); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:72: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:72: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_catch_const_cast() const { try { fg_MayThrow(); } catch (...) { const_cast<CActorT *>(this)->m_Set = 1; } } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:73: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:73: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
};
struct CActorC : CActor
{
	int const m_Const = 0;
	void f_catch_cast() { try { fg_MayThrow(); } catch (...) { const_cast<int &>(m_Const) = 1; } } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:61: warning: 'm_Const' is const, which coroutines rely on to keep what they look up in it across suspen{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:61: warning: 'm_Const' is const, which coroutines rely on to keep what they look up in it across suspen{{.*}}
	void f_catch_cast_nothrow() { try { g_I = 1; } catch (...) { const_cast<int &>(m_Const) = 1; } } // C (never runs)
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:63: warning: 'm_Const' is const, which coroutines rely on to keep what they look up in it across suspen{{.*}}
};

}
namespace NCanThrow
{
inline int g_I;
struct CPoly { virtual ~CPoly(); virtual void f_V(); };
struct CDerived : CPoly {};
struct CThrowCtor { CThrowCtor(); };
struct CThrowCopy { CThrowCopy(); CThrowCopy(CThrowCopy const &); };
struct CThrowDtor { ~CThrowDtor() noexcept(false); };
struct CThrowConv { operator int () const; };
struct CThrowOp { CThrowOp operator + (CThrowOp const &) const; CThrowOp &operator = (CThrowOp const &); };
int fg_ThrowInt();
void fg_DefaultThrows(int = fg_ThrowInt()) noexcept;
void fg_TakesCopy(CThrowCopy) noexcept;
void fg_TakesInt(int) noexcept;
void fg_TakesCtor(CThrowCtor const &) noexcept;
CThrowDtor fg_GivesDtor() noexcept;
constexpr int fg_Constexpr(int _X) { return _X ? throw 1 : 0; }
template <typename T> void fg_Template(T);
inline void (*g_pf)() = nullptr;
inline CPoly *g_pPoly = nullptr;
inline CThrowCopy g_Copy;
inline CThrowConv g_Conv;
inline CThrowOp g_OpA, g_OpB;
struct CActorX : CActor
{
	DMibSetInConstructor int m_Set = 0;
	void f_new() { try { int *p = new int; (void)p; } catch (...) { m_Set = 1; } } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:66: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:66: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_virtual() { try { g_pPoly->f_V(); } catch (...) { m_Set = 1; } } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:59: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:59: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_dtor() { try { CThrowDtor x; (void)x; } catch (...) { m_Set = 1; } } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:63: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:63: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_lambda_throw() { try { [] { throw 1; }(); } catch (...) { m_Set = 1; } } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:67: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:67: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_temp_arg() { try { fg_TakesCtor(CThrowCtor()); } catch (...) { m_Set = 1; } } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:72: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:72: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_constexpr() { try { g_I = fg_Constexpr(g_I); } catch (...) { m_Set = 1; } } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:70: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:70: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_stmt_expr() { try { g_I = ({ fg_ThrowInt(); }); } catch (...) { m_Set = 1; } } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:73: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:73: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_local_init() { try { int x = fg_ThrowInt(); (void)x; } catch (...) { m_Set = 1; } } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:78: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:78: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
};

}
