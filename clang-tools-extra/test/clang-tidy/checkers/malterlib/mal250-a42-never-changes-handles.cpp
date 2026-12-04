// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OLD %s malterlib-actor-phase,malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: old}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=NEW %s malterlib-actor-phase,malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.NewEngineRules: 'DMibStaticStorage;DMibActorEntriesOf;DMibReturnsPart;DMibReturnsThreadLocal;DMibSetInConstructor'}}" -- -I %S/Inputs

// Assignment 42, the members that never change (CONTRACTS.md §2.2 A5; SOLVER.md §9j): a HANDLE of the member held in a
// local (an iterator of a declared owner: begin, end, f_GetIterator, a lookup), design (b): a local of a trusted handle
// type (CONTRACTS.md §1.C.6) whose cell the cells pass leaves EXACT is followed, a read through it is a read of the member
// and a write a change reported at the write; any other local holding a handle of it (its address taken, given by
// reference, an operation of the handle that isn't trusted, made by a call that isn't its own constructor or its
// owner's iterator accessor) leaves where the handle is made. The TCMap and TCLinkedList of the lit header have no
// const twin of f_GetIterator: there both engines report the call. CActorC: a handle given to a call or assigned to a
// member in a constructor leaves (the old engine's handle given to a call). Marks: // W wrong, // C correct code (A5's
// text); SOLVER.md §9j has the table with both engines.
#include "malterlib-actor-phase.h"
using namespace NMib::NContainer;
namespace NMib::NContainer
{
	template <typename t_CValue>
	struct TCSet
	{
		struct CIteratorConst
		{
			t_CValue const &operator * () const;
			t_CValue const *operator -> () const;
			CIteratorConst &operator ++ ();
			bool operator == (CIteratorConst const &) const;
		};
		struct CIterator
		{
			t_CValue &operator * () const;
			t_CValue *operator -> () const;
			CIterator &operator ++ ();
			CIterator operator ++ (int);
			CIterator &operator += (int);
			bool operator == (CIterator const &) const;
			operator CIteratorConst () const;
			explicit operator bool () const;
			CIterator f_GetIterator() const;
			t_CValue *f_GetCurrent() const;
			operator t_CValue * () const;
			void f_Next();
			void f_Remove();
		};
		CIterator f_GetIterator();
		CIteratorConst f_GetIterator() const;
		CIterator f_Find(int const &_Key);
		CIteratorConst f_Find(int const &_Key) const;
		CIterator begin();
		CIterator end();
		CIteratorConst begin() const;
		CIteratorConst end() const;
	};
}
struct CVal
{
	int m_X;
};
inline int g_I;
inline bool g_B;
using CMapIt = TCMap<int, int>::CIterator;
using CListIt = TCLinkedList<CVal>::CIterator;
using CSetIt = TCSet<int>::CIterator;
inline CMapIt g_It;
void fg_ByValue(CMapIt);
void fg_ByRef(CMapIt &);
void fg_ByConstRef(CMapIt const &);
void fg_SetByValue(CSetIt);
void fg_SByValue(CSetIt);
void fg_SByRef(CSetIt &);
void fg_SByConstRef(CSetIt const &);
inline CSetIt g_SIt;
template <typename F> void fg_Later(F _f);
TCFuture<int> fg_Wait();
bool fg_Cond();
struct CActorH : CActor
{
	DMibSetInConstructor TCMap<int, int> m_M;
	DMibSetInConstructor TCMap<int, CVal> m_MV;
	DMibSetInConstructor TCLinkedList<CVal> m_L;
	DMibSetInConstructor TCSet<int> m_S;
	DMibSetInConstructor TCSet<CVal> m_SV;
	TCSet<int> m_OtherS;
	TCSet<int>::CIterator m_SKept;
	TCMap<int, int> m_OtherM;
	CMapIt m_Kept;
	// made by begin / end / f_GetIterator / a lookup, read through and written through
	void f_begin_read() { auto It = m_S.begin(); g_I = *It; } // C
	void f_begin_write() { auto It = m_S.begin(); *It = 1; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:48: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:48: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_end_read() { auto It = m_S.end(); g_I = *It; } // C
	void f_end_write() { auto It = m_S.end(); *It = 1; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:44: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:44: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_get_read() { auto It = m_M.f_GetIterator(); g_I = *It; } // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:32: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:32: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_get_write() { auto It = m_M.f_GetIterator(); *It = 1; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:33: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:33: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_lookup_read() { auto It = m_M.f_GetIterator(1); g_I = *It; } // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:35: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:35: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_lookup_write() { auto It = m_M.f_GetIterator(1); *It = 1; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:36: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:36: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_arrow_read() { auto It = m_MV.f_GetIterator(); g_I = It->m_X; } // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:34: warning: 'm_MV' is declared to change only while its object is made (DMibSetInConstructor), but is {{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:34: warning: 'm_MV' is declared to change only while its object is made (DMibSetInConstructor), but is {{.*}}
	void f_arrow_write() { auto It = m_MV.f_GetIterator(); It->m_X = 1; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:35: warning: 'm_MV' is declared to change only while its object is made (DMibSetInConstructor), but is {{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:35: warning: 'm_MV' is declared to change only while its object is made (DMibSetInConstructor), but is {{.*}}
	void f_list_read() { auto It = m_L.f_GetIterator(); g_I = It->m_X; } // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:33: warning: 'm_L' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:33: warning: 'm_L' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_list_write() { auto It = m_L.f_GetIterator(); It->m_X = 1; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:34: warning: 'm_L' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:34: warning: 'm_L' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_list_current_read() { auto It = m_L.f_GetIterator(); g_I = It.f_GetCurrent()->m_X; } // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:41: warning: 'm_L' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:41: warning: 'm_L' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_list_current_write() { auto It = m_L.f_GetIterator(); It.f_GetCurrent()->m_X = 1; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:42: warning: 'm_L' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:42: warning: 'm_L' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_list_convert_read() { auto It = m_L.f_GetIterator(); CVal *p = It; g_I = p->m_X; } // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:41: warning: 'm_L' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:41: warning: 'm_L' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_list_convert_write() { auto It = m_L.f_GetIterator(); CVal *p = It; p->m_X = 1; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:42: warning: 'm_L' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:42: warning: 'm_L' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_bool_read() { auto It = m_M.f_GetIterator(); g_B = bool(It); } // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:33: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:33: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_compare_read() { auto It = m_S.begin(); g_B = It == m_S.end(); } // C
	// stepped
	void f_step_read() { auto It = m_M.f_GetIterator(); ++It; g_I = *It; } // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:33: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:33: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_step_write() { auto It = m_M.f_GetIterator(); ++It; *It = 1; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:34: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:34: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_poststep_write() { auto It = m_S.begin(); *It++ = 1; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:51: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:51: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_plusequal_write() { auto It = m_S.begin(); It += 1; *It = 1; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:61: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:61: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_next_read() { auto It = m_M.f_GetIterator(); It.f_Next(); g_I = *It; } // W (text: any other member function is a change)
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:33: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:33: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_loop_read() { for (auto It = m_M.f_GetIterator(); It; ++It) g_I += *It; } // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:38: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:38: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_loop_write() { for (auto It = m_M.f_GetIterator(); It; ++It) *It = 1; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:39: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:39: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_remove() { auto It = m_M.f_GetIterator(); It.f_Remove(); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:30: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:30: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	// copied
	void f_copy_read() { auto It = m_M.f_GetIterator(); auto J = It; g_I = *J; } // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:33: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:33: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_copy_write() { auto It = m_M.f_GetIterator(); auto J = It; *J = 1; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:34: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:34: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_copyassign_write() { auto It = m_M.f_GetIterator(); CMapIt J; J = It; *J = 1; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:40: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:40: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	// re-assigned from another container
	void f_reassign_other_write() { auto It = m_M.f_GetIterator(); It = m_OtherM.f_GetIterator(); *It = 1; } // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:44: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:44: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_reassign_other_read() { auto It = m_M.f_GetIterator(); It = m_OtherM.f_GetIterator(); g_I = *It; } // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:43: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:43: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_reassign_to_m_write() { auto It = m_OtherM.f_GetIterator(); It = m_M.f_GetIterator(); *It = 1; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:74: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:74: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_reassign_cond_write() { auto It = m_OtherM.f_GetIterator(); if (fg_Cond()) It = m_M.f_GetIterator(); *It = 1; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:89: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:89: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	// passed on by value / by reference
	void f_by_value() { auto It = m_M.f_GetIterator(); fg_ByValue(It); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:32: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:32: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_by_ref() { auto It = m_M.f_GetIterator(); fg_ByRef(It); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:30: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:30: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_by_const_ref() { auto It = m_M.f_GetIterator(); fg_ByConstRef(It); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:36: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:36: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_set_by_value() { auto It = m_S.begin(); fg_SetByValue(It); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:49: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:49: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	// captured
	void f_capref_inplace_read() { auto It = m_M.f_GetIterator(); [&] { g_I = *It; }(); } // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:43: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:43: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_capref_inplace_write() { auto It = m_M.f_GetIterator(); [&] { *It = 1; }(); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:44: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:44: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_capcopy_inplace_read() { auto It = m_M.f_GetIterator(); [It] { g_I = *It; }(); } // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:44: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:44: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_capcopy_inplace_write() { auto It = m_M.f_GetIterator(); [It] { *It = 1; }(); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:45: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:45: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_capref_leaves_read() { auto It = m_M.f_GetIterator(); fg_Later([&] { g_I = *It; }); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:42: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:42: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_capcopy_leaves_read() { auto It = m_M.f_GetIterator(); fg_Later([It] { g_I = *It; }); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:43: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:43: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	// a handle of a handle
	void f_hoh_read() { auto It = m_M.f_GetIterator(); auto J = It.f_GetIterator(); g_I = *J; } // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:32: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:32: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_hoh_write() { auto It = m_M.f_GetIterator(); auto J = It.f_GetIterator(); *J = 1; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:33: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:33: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_hoh_list_write() { auto It = m_L.f_GetIterator(); auto J = It.f_GetIterator(); J->m_X = 1; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:38: warning: 'm_L' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:38: warning: 'm_L' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	// a const and a non-const handle type
	void f_const_call_read() const { auto It = m_S.begin(); g_I = *It; } // C
	void f_as_const_read() { auto It = static_cast<TCSet<int> const &>(m_S).begin(); g_I = *It; } // C
	void f_converted_const_read() { TCSet<int>::CIteratorConst It = m_S.begin(); g_I = *It; } // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:66: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:66: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	// its address taken, kept, returned, in a coroutine
	void f_address_read() { auto It = m_M.f_GetIterator(); auto *p = &It; g_I = **p; } // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:36: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:36: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_address_write() { auto It = m_M.f_GetIterator(); auto *p = &It; **p = 1; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:37: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:37: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_kept_member() { auto It = m_M.f_GetIterator(); m_Kept = It; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:35: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:35: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_kept_global() { auto It = m_M.f_GetIterator(); g_It = It; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:35: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:35: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	CMapIt f_returned() { auto It = m_M.f_GetIterator(); return It; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:34: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:34: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	TCFuture<int> f_coro_read() { auto It = m_M.f_GetIterator(); co_await fg_Wait(); co_return *It; } // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:42: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:94: warning: 'It' refers into the data of the actor and is used after a suspension, during which other {{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-3]]:42: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-4]]:94: warning: 'It' refers into the data of the actor and is used after a suspension, during which other {{.*}}
	TCFuture<int> f_coro_write() { auto It = m_M.f_GetIterator(); co_await fg_Wait(); *It = 1; co_return 0; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:43: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:85: warning: 'It' refers into the data of the actor and is used after a suspension, during which other {{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-3]]:43: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-4]]:85: warning: 'It' refers into the data of the actor and is used after a suspension, during which other {{.*}}
	// in a constructor
	CActorH() { auto It = m_M.f_GetIterator(); *It = 1; } // C
	CActorH(int) { auto It = m_M.f_GetIterator(); fg_Later([It] { *It = 2; }); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:57: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:58: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	CActorH(char) { auto It = m_M.f_GetIterator(); m_Kept = It; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:49: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:49: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	// THE SAME CELLS on an owner whose accessors have const twins (TCSet)
	// made by begin / end / f_GetIterator / a lookup, read through and written through
	void f_s_begin_read() { auto It = m_S.begin(); g_I = *It; } // C
	void f_s_begin_write() { auto It = m_S.begin(); *It = 1; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:50: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:50: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_s_end_read() { auto It = m_S.end(); g_I = *It; } // C
	void f_s_end_write() { auto It = m_S.end(); *It = 1; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:46: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:46: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_s_get_read() { auto It = m_S.f_GetIterator(); g_I = *It; } // C
	void f_s_get_write() { auto It = m_S.f_GetIterator(); *It = 1; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:56: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:56: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_s_lookup_read() { auto It = m_S.f_Find(1); g_I = *It; } // C
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:37: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_s_lookup_write() { auto It = m_S.f_Find(1); *It = 1; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:53: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:38: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_s_arrow_read() { auto It = m_SV.f_GetIterator(); g_I = It->m_X; } // C
	void f_s_arrow_write() { auto It = m_SV.f_GetIterator(); It->m_X = 1; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:59: warning: 'm_SV' is declared to change only while its object is made (DMibSetInConstructor), but is {{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:59: warning: 'm_SV' is declared to change only while its object is made (DMibSetInConstructor), but is {{.*}}
	void f_s_list_read() { auto It = m_SV.f_GetIterator(); g_I = It->m_X; } // C
	void f_s_list_write() { auto It = m_SV.f_GetIterator(); It->m_X = 1; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:58: warning: 'm_SV' is declared to change only while its object is made (DMibSetInConstructor), but is {{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:58: warning: 'm_SV' is declared to change only while its object is made (DMibSetInConstructor), but is {{.*}}
	void f_s_list_current_read() { auto It = m_SV.f_GetIterator(); g_I = It.f_GetCurrent()->m_X; } // C
	void f_s_list_current_write() { auto It = m_SV.f_GetIterator(); It.f_GetCurrent()->m_X = 1; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:66: warning: 'm_SV' is declared to change only while its object is made (DMibSetInConstructor), but is {{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:66: warning: 'm_SV' is declared to change only while its object is made (DMibSetInConstructor), but is {{.*}}
	void f_s_list_convert_read() { auto It = m_SV.f_GetIterator(); CVal *p = It; g_I = p->m_X; } // C
	void f_s_list_convert_write() { auto It = m_SV.f_GetIterator(); CVal *p = It; p->m_X = 1; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:80: warning: 'm_SV' is declared to change only while its object is made (DMibSetInConstructor), but is {{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:80: warning: 'm_SV' is declared to change only while its object is made (DMibSetInConstructor), but is {{.*}}
	void f_s_bool_read() { auto It = m_S.f_GetIterator(); g_B = bool(It); } // C
	void f_s_compare_read() { auto It = m_S.begin(); g_B = It == m_S.end(); } // C
	// stepped
	void f_s_step_read() { auto It = m_S.f_GetIterator(); ++It; g_I = *It; } // C
	void f_s_step_write() { auto It = m_S.f_GetIterator(); ++It; *It = 1; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:63: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:63: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_s_poststep_write() { auto It = m_S.begin(); *It++ = 1; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:53: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:53: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_s_plusequal_write() { auto It = m_S.begin(); It += 1; *It = 1; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:63: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:63: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_s_next_read() { auto It = m_S.f_GetIterator(); It.f_Next(); g_I = *It; } // W (text: any other member function is a change)
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:56: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:35: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_s_loop_read() { for (auto It = m_S.f_GetIterator(); It; ++It) g_I += *It; } // C
	void f_s_loop_write() { for (auto It = m_S.f_GetIterator(); It; ++It) *It = 1; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:72: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:72: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_s_remove() { auto It = m_S.f_GetIterator(); It.f_Remove(); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:53: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:32: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	// copied
	void f_s_copy_read() { auto It = m_S.f_GetIterator(); auto J = It; g_I = *J; } // C
	void f_s_copy_write() { auto It = m_S.f_GetIterator(); auto J = It; *J = 1; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:70: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:70: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_s_copyassign_write() { auto It = m_S.f_GetIterator(); CSetIt J; J = It; *J = 1; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:73: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:73: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	// re-assigned from another container
	void f_s_reassign_other_write() { auto It = m_S.f_GetIterator(); It = m_OtherS.f_GetIterator(); *It = 1; } // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:67: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:46: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_s_reassign_other_read() { auto It = m_S.f_GetIterator(); It = m_OtherS.f_GetIterator(); g_I = *It; } // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:66: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:45: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_s_reassign_to_m_write() { auto It = m_OtherS.f_GetIterator(); It = m_S.f_GetIterator(); *It = 1; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:71: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:71: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_s_reassign_cond_write() { auto It = m_OtherS.f_GetIterator(); if (fg_Cond()) It = m_S.f_GetIterator(); *It = 1; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:86: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:86: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	// passed on by value / by reference
	void f_s_by_value() { auto It = m_S.f_GetIterator(); fg_SByValue(It); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:55: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:55: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_s_by_ref() { auto It = m_S.f_GetIterator(); fg_SByRef(It); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:53: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:32: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_s_by_const_ref() { auto It = m_S.f_GetIterator(); fg_SByConstRef(It); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:59: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:38: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_s_set_by_value() { auto It = m_S.begin(); fg_SetByValue(It); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:51: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:51: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	// captured
	void f_s_capref_inplace_read() { auto It = m_S.f_GetIterator(); [&] { g_I = *It; }(); } // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:66: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_s_capref_inplace_write() { auto It = m_S.f_GetIterator(); [&] { *It = 1; }(); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:67: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:73: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_s_capcopy_inplace_read() { auto It = m_S.f_GetIterator(); [It] { g_I = *It; }(); } // C
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:68: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_s_capcopy_inplace_write() { auto It = m_S.f_GetIterator(); [It] { *It = 1; }(); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:75: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:69: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_s_capref_leaves_read() { auto It = m_S.f_GetIterator(); fg_Later([&] { g_I = *It; }); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:74: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:44: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_s_capcopy_leaves_read() { auto It = m_S.f_GetIterator(); fg_Later([It] { g_I = *It; }); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:75: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:76: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	// a handle of a handle
	void f_s_hoh_read() { auto It = m_S.f_GetIterator(); auto J = It.f_GetIterator(); g_I = *J; } // C
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:64: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_s_hoh_write() { auto It = m_S.f_GetIterator(); auto J = It.f_GetIterator(); *J = 1; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:85: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:65: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_s_hoh_list_write() { auto It = m_SV.f_GetIterator(); auto J = It.f_GetIterator(); J->m_X = 1; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:91: warning: 'm_SV' is declared to change only while its object is made (DMibSetInConstructor), but is {{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:71: warning: 'm_SV' is declared to change only while its object is made (DMibSetInConstructor), but is {{.*}}
	// a const and a non-const handle type
	void f_s_const_call_read() const { auto It = m_S.begin(); g_I = *It; } // C
	void f_s_as_const_read() { auto It = static_cast<TCSet<int> const &>(m_S).begin(); g_I = *It; } // C
	void f_s_converted_const_read() { TCSet<int>::CIteratorConst It = m_S.begin(); g_I = *It; } // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:68: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:68: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	// its address taken, kept, returned, in a coroutine
	void f_s_address_read() { auto It = m_S.f_GetIterator(); auto *p = &It; g_I = **p; } // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:69: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:38: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_s_address_write() { auto It = m_S.f_GetIterator(); auto *p = &It; **p = 1; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:70: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:39: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_s_kept_member() { auto It = m_S.f_GetIterator(); m_SKept = It; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:58: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:58: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_s_kept_global() { auto It = m_S.f_GetIterator(); g_SIt = It; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:58: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:58: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	CSetIt f_s_returned() { auto It = m_S.f_GetIterator(); return It; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:57: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:64: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	TCFuture<int> f_s_coro_read() { auto It = m_S.f_GetIterator(); co_await fg_Wait(); co_return *It; } // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:85: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:85: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	TCFuture<int> f_s_coro_write() { auto It = m_S.f_GetIterator(); co_await fg_Wait(); *It = 1; co_return 0; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:86: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:86: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	// in a constructor
	CActorH(float) { auto It = m_S.f_GetIterator(); *It = 1; } // C
	CActorH(double) { auto It = m_S.f_GetIterator(); fg_Later([It] { *It = 2; }); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:60: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:61: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	CActorH(short) { auto It = m_S.f_GetIterator(); m_SKept = It; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:50: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:50: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
};
using NMib::fg_Move;
struct CActorC : CActor
{
	DMibSetInConstructor TCSet<int> m_S;
	CSetIt m_SKept;
	CActorC(int) { m_SKept = m_S.f_GetIterator(); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:17: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:17: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	CActorC(char) { fg_SByValue(m_S.f_GetIterator()); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:18: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:18: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	CActorC(short) { auto It = m_S.f_GetIterator(); fg_SByValue(It); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:50: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:50: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	CActorC(long) { auto It = m_S.f_GetIterator(); m_SKept = fg_Move(It); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:49: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:28: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	CActorC(float) { auto It = m_S.f_GetIterator(); m_SKept = It; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:50: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:50: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	CActorC(double) { auto It = m_S.f_GetIterator(); CSetIt J(fg_Move(It)); *J = 1; } // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:58: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:30: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	CActorC(bool) { fg_SByConstRef(m_S.f_GetIterator()); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:18: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:18: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	CActorC(unsigned) { auto It = m_S.f_GetIterator(); fg_SByConstRef(It); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:53: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:32: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_1() { m_SKept = m_S.f_GetIterator(); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:15: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:15: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_2() { fg_SByValue(m_S.f_GetIterator()); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:15: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:15: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_4() { auto It = m_S.f_GetIterator(); m_SKept = fg_Move(It); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:46: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:25: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_6() { auto It = m_S.f_GetIterator(); CSetIt J(fg_Move(It)); *J = 1; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:53: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:25: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_7() { auto It = m_S.f_GetIterator(); CSetIt J(fg_Move(It)); g_I = *J; } // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:53: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:25: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
};
