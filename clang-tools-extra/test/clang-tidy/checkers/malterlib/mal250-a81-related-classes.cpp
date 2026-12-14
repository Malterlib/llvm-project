// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: on}}" -- -I %S/Inputs

// Assignment 81 item 2 (the coordinator's D3 decision of 2026-12-13, the real-code audits' F4): a class counts as a
// listed container's own code when it is nested in it, a function of it the lists say makes it (an iterator, a view),
// it is the class an entry-giving function gives (its node), or a base of one in the container's namespace. Their
// functions are never walked; an iterator's or node's access to the entry, its key or its value gives the container's
// entry (no view, no handle); an iterator's removing function is the removal; everything else of theirs reads. The
// model gives each class bodies here (in the real headers, walking them joined the view into the node the loop
// variable is: `E.f_Key()` and an entry given to a function were "given away"). Lines marked W must warn, C must not.
#include "malterlib-actor-phase.h"

namespace NMib::NRel
{
	template <typename t_CKey, typename t_CValue>
	struct TCRelNode
	{
		t_CKey m_Key;
		t_CValue m_Value;
		TCRelNode *m_pNext = nullptr;
		t_CKey &f_Key() & { return m_Key; }
		t_CValue &f_Value() & { return m_Value; }
	};
	namespace NPrivate
	{
		template <typename t_CMap>
		struct TCRelIterator
		{
			typename t_CMap::CNode *m_pNode = nullptr;
			t_CMap *m_pMap = nullptr;
			explicit operator bool() const { return m_pNode != nullptr; }
			void operator ++() { m_pNode = m_pNode->m_pNext; }
			operator typename t_CMap::CNode *() const { return m_pNode; }
			typename t_CMap::CNode &operator *() const { return *m_pNode; }
			typename t_CMap::CNode *operator ->() const { return m_pNode; }
			bool operator ==(TCRelIterator const &_Other) const { return m_pNode == _Other.m_pNode; }
			void f_Remove() { m_pMap->f_Remove(m_pNode->m_Key); }
		};
	}
	template <typename t_CKey, typename t_CValue>
	struct TCMap
	{
		using CNode = TCRelNode<t_CKey, t_CValue>;
		using CIterator = NPrivate::TCRelIterator<TCMap>;
		CNode *m_pFirst = nullptr;
		struct CEntries
		{
			TCMap *m_pMap;
		};
		CEntries f_Entries() & { return CEntries{this}; }
		friend CIterator begin(CEntries const &_Entries) { return CIterator{_Entries.m_pMap->m_pFirst, _Entries.m_pMap}; }
		friend CIterator end(CEntries const &) { return CIterator{}; }
		CIterator f_GetIterator() { return CIterator{m_pFirst, this}; }
		void f_Remove(t_CKey const &_Key);
		void f_Clear();
		t_CValue *f_FindEqual(t_CKey const &_Key);
	};
}
using namespace NMib::NConcurrency;
void fg_Use(int const &_Value);
void fg_UseValue(CStr const &_Value);
struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) NMib::NRel::TCMap<int, CStr> mp_Items;
	void f_Read() // C
	{
		for (auto &Entry : mp_Items.f_Entries())
		{
			auto &Key = Entry.f_Key(); // C
			fg_Use(Key); // C
			fg_UseValue(Entry.f_Value()); // C
		}
	}
	void f_ReadIterator() // C
	{
		for (auto It = mp_Items.f_GetIterator(); It; ++It)
			fg_UseValue(It.operator->()->f_Value()); // C
	}
	void f_Remove() // W
	{
		for (auto It = mp_Items.f_GetIterator(); It; ++It)
			It.f_Remove(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_Items' is declared to lose entries only in Destroy, but i{{.*}}
	}
};
