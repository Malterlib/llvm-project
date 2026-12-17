// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs -DORDER_A

// From the thirteenth review's e02-related-order.cpp (Assignment 89 group 1x): the same reports in both orders.
// CCursor is related (what TCPool<T>::CIterator::f_Cursor gives) in both orders: the same verdict in both (its own code
// on its own object; the actor reached through its pointer member is judged once its own object needs a proof, E1).
// e02: related classes (section 4) and the order of the roots. CCursor is what TCPool's iterator gives (a class any
// function of a related class gives, in the container's namespace): related, so its code is the container's own.
// TCPool<CEntry> is never the type of an annotated member: it is expanded only when a class nested in it is asked.
// ORDER_A: CCursor's function before the nested class's function; else after. The report must not depend on it.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
namespace NE
{
	struct CEntry { int m_Value = 0; };
	struct CApp;
	struct CCursor { CApp *m_pApp = nullptr; void f_X(); };
	template <typename T>
	struct TCPool
	{
		struct CIterator { CCursor *f_Cursor(); };
		struct CNested { CApp *m_pApp = nullptr; void f_N(); };
		T *f_Find(int _Key);
		CIterator f_GetIterator();
		void f_Clear();
	};
	struct CApp : CPhaseActor
	{
		DMibActorEntries(Destroy) TCMap<int, CEntry> mp_Items;
		TCPool<CEntry> mp_Pool;
	};
#ifdef ORDER_A
	inline void CCursor::f_X() { m_pApp->mp_Items.f_Clear(); } // W? (the same verdict in both orders)
#endif
	template <typename T> void TCPool<T>::CNested::f_N() { m_pApp->mp_Items.f_Clear(); } // W? listed own code (nested)
	template struct TCPool<CEntry>;
#ifndef ORDER_A
	inline void CCursor::f_X() { m_pApp->mp_Items.f_Clear(); } // W? (the same verdict in both orders)
#endif
}
