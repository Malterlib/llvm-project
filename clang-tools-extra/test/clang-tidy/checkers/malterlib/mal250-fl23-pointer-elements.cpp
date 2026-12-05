// RUN: %check_clang_tidy -check-suffix=NEW -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=OLD -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: old}}" -- -I %S/Inputs

// Fix list 23 (reviews/audit-sixth-5): what a trusted handle's operation gives is compared with the ELEMENT type of
// the owner that gives the handle first: on a container of pointers every `*It` is a reference to the element (a
// pointer), a view of the element, not "a reference to a pointer". A write OF the element changes the member; a write
// THROUGH it changes what it points to, not the member (lines marked // W must warn, // C must stay clean, under the
// new engine). Then the audit's stated limits, both engines silent, pinned as they are.
#include "malterlib-actor-phase.h"
struct CVal { int m_X; };
inline CVal *g_pVal;
inline CVal **g_ppVal;
namespace NFl23
{
	template <typename T>
	struct TCSet
	{
		struct CIteratorConst
		{
			T const &operator * () const;
			T const *operator -> () const;
			CIteratorConst &operator ++ ();
			bool operator == (CIteratorConst const &) const;
			explicit operator bool () const;
		};
		struct CIterator
		{
			T *m_pCur;
			T &operator * () const;
			T *operator -> () const;
			CIterator &operator ++ ();
			bool operator == (CIterator const &) const;
			explicit operator bool () const;
			T *(&f_PtrArr() const)[1];
			T *operator < (CIterator const &) const;
		};
		CIterator begin();
		CIterator end();
		CIteratorConst begin() const;
		CIteratorConst end() const;
		CIterator f_GetIterator();
		CIteratorConst f_GetIterator() const;
	};
}
using NFl23::TCSet;
struct CApp : CActor
{
	void f_LoopRead() { for (auto It = mp_Pointers.f_GetIterator(); It; ++It) g_pVal = *It; } // C
	void f_LoopReadThrough() { for (auto It = mp_Pointers.f_GetIterator(); It; ++It) (void)(*It)->m_X; } // C
	void f_LoopWriteThrough() { for (auto It = mp_Pointers.f_GetIterator(); It; ++It) (*It)->m_X = 1; } // C what it points to
	void f_RangeWriteThrough() { for (CVal *p : mp_Pointers) p->m_X = 1; } // C
	void f_WriteElement() { auto It = mp_Pointers.f_GetIterator(); *It = nullptr; } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:65: warning: 'mp_Pointers' is declared to change only while its object is{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:65: warning: 'mp_Pointers' is declared to change only while its object is{{.*}}
	void f_LoopWriteElement() { for (auto It = mp_Pointers.f_GetIterator(); It; ++It) *It = nullptr; } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:84: warning: 'mp_Pointers' is declared to change only while its object is{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:84: warning: 'mp_Pointers' is declared to change only while its object is{{.*}}
	void f_RangeWriteElement() { for (auto &p : mp_Pointers) p = nullptr; } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:59: warning: 'mp_Pointers' is declared to change only while its object is{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:59: warning: 'mp_Pointers' is declared to change only while its object is{{.*}}
	void f_ElementAddressKept() { auto It = mp_Pointers.f_GetIterator(); g_ppVal = &*It; } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:71: warning: 'mp_Pointers' is declared to change only while its object is{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:71: warning: 'mp_Pointers' is declared to change only while its object is{{.*}}
	// The stated limits (reviews/audit-sixth-5): both engines silent.
	// 1: a reference to an array of the handle's own pointers is taken for a view of the element.
	void f_PtrArray() { auto It = mp_Values.f_GetIterator(); It.f_PtrArr()[0]->m_X = 1; } // limit
	// 2: comparison operators are trusted whatever they give.
	void f_Compare() { auto It = mp_Values.f_GetIterator(); (It < It)->m_X = 1; } // limit
	// 3: a const_cast of what a handle gives as const.
	void f_ConstCast() const { auto It = mp_Values.begin(); const_cast<CVal &>(*It).m_X = 1; } // limit
	DMibSetInConstructor TCSet<CVal *> mp_Pointers;
	DMibSetInConstructor TCSet<CVal> mp_Values;
};
