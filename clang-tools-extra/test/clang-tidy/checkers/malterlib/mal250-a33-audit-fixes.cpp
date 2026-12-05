// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=NEW %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OLD %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: old}}" -- -I %S/Inputs

// Assignment 33, after the audit of the refinements (CONTRACTS.md §2.3 "After the audit of the refinements"; the new
// engine only). Four places where the old engine reports wrong code and the refined new engine was silent:
// (1) the uses of Member's iterators and handles are the CLOSED list (a test, a step, `*`, `->`, a conversion to the
//     element, `f_GetCurrent`, `f_GetResult`, `f_Next`, `f_Prev`, `f_Remove`, `f_GetIterator() const`, and by name the
//     real framework's observers of a declared owner's iterators and handles: `f_WasCreated`, `f_GetKey`, `f_GetLen`,
//     `f_IsEmpty`), not any const member function: a `mutable` member lets a const one re-point it;
// (2) a call on Member that is a REMOVAL (RemovingMethods: `f_Extract`) gives no iterator or handle of Member: what it
//     returns has left Member;
// (3) a handle or iterator is credited only of Member reached without a pointer member on the object path (the
//     actor's own Member, also through by-value members and bases): a pointer member re-pointed while it lives would
//     leave it walking another object's Member;
// (4) P6's twin is otherwise identical, also in its result type, and neither is a template;
// (5) in a function where the phase rule allows removals from Member (one of its removal phases, its class's
//     constructor or destructor) the refinements credit nothing, since nothing reports a removal between an iterator's
//     or handle's making and its use there; lookups and `*` stay as the old engine has them, and so does the gap the
//     two engines share there (a lookup or `*`, a removal, the use: a stated limit).
#include "malterlib-actor-phase.h"
// A model collection's lookup or insertion: a part of the collection, read by its const view.
template <typename t_CResult, typename t_CObject> t_CResult fg_ModelResult(DMibReturnsPart() t_CObject const &_Object);

namespace NA33AuditFixes
{
	struct CEntry { int m_Value = 0; };
	extern CEntry g_Foreign;

	// As Malterlib_Container_Map_Result.h: made only by the map.
	template <typename t_CReturn>
	struct TCMapResult
	{
		bool f_WasCreated() const;
		operator t_CReturn ();
		t_CReturn f_GetResult();
		t_CReturn operator * ();
	private:
		template <typename, typename> friend struct TCMap;
		TCMapResult(t_CReturn _Return, bool _bWasCreated);
		t_CReturn mp_Return;
		bool mp_bWasCreated;
	};

	// A declared owner (NodeStableContainers TCMap) with the real TCMap's shapes, an iterator a const member function
	// of which re-points it, and the node handle a removal gives.
	template <typename t_CKey, typename t_CValue>
	struct TCMap
	{
		using CKey = t_CKey;
		using CValue = t_CValue;
		using value_type = t_CValue;
		using CMapResult = TCMapResult<t_CValue &>;
		struct CIterator
		{
			explicit operator bool () const;
			operator t_CValue * () const;
			t_CValue *operator -> () const;
			t_CValue *f_GetCurrent() const;
			CIterator f_GetIterator() const;
			void operator ++ ();
			bool operator == (CIterator const &_Other) const;
			CKey const &f_GetKey() const;
			unsigned long f_GetLen() const;
			int f_GetOther() const; // const, but not on the list
			void f_Retarget(TCMap const &_Map) const; // const, yet re-points it (a mutable member)
			void f_Remove();
			mutable t_CValue *mp_pAt = nullptr;
		};
		struct CNodeHandle
		{
			t_CValue &operator * () const;
			t_CValue *operator -> () const;
			explicit operator bool () const;
			bool f_IsEmpty() const;
		};
		CIterator f_GetIterator();
		template <typename tf_CKey>
		CMapResult operator () (tf_CKey &&_Key);
		template <typename tf_CKey>
		t_CValue *f_FindEqual(tf_CKey &&_Key) { return fg_ModelResult<t_CValue *>(*this); }
		template <typename tf_CKey>
		CNodeHandle f_Extract(tf_CKey &&_Key); // a removal: the node leaves the map
		template <typename tf_CKey>
		CNodeHandle f_FindNode(tf_CKey &&_Key) { return fg_ModelResult<CNodeHandle>(*this); } // not a removal
		void f_Clear();
		void f_ExtractAndInsert(TCMap &_Source, CIterator const &_Iterator) {}
	};

	// A declared owner by name (OwnerTypes TCVector=buffer): the real twin, and pairs that only look alike, whose
	// non-const forms write a foreign pointer through the parameter.
	template <typename t_CData>
	struct TCVector
	{
		using value_type = t_CData;
		t_CData &f_Insert(t_CData const &_Data);
		t_CData &f_Insert(t_CData &_Data);
		void f_Put(t_CData &_Data) { _Data = reinterpret_cast<t_CData>(&g_Foreign); }
		bool f_Put(t_CData const &_Data);
		template <typename T>
		void f_Place(T &_Data) { _Data = reinterpret_cast<T>(&g_Foreign); }
		void f_Place(t_CData const &_Data);
	};

	void fg_SwapHandles(TCMapResult<CEntry &> &_Left, TCMapResult<CEntry &> &_Right);

	struct CInner
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:9: warning: 'CInner' declares 'mp_pCur', a member declared to hold entries of 'mp_Map' (DMib{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:9: warning: 'CInner' declares 'mp_pCur', a member declared to hold entries of 'mp_Map' (DMib{{.*}}
	{
		DMibActorEntries(Destroy) TCMap<int, CEntry> mp_Map;
		DMibActorEntriesOf(mp_Map) CEntry *mp_pCur = nullptr;
	};

	struct CAppBase : NMib::NConcurrency::CPhaseActor
	{
		DMibActorEntries(Destroy) TCMap<int, CEntry> mp_BaseMap;
		DMibActorEntriesOf(mp_BaseMap) CEntry *mp_pBaseCur = nullptr;
	};

	struct CApp : CAppBase
	{
		DMibActorEntries(Destroy) TCMap<int, CEntry> mp_Map;
		DMibActorEntries(Destroy) TCMap<int, CEntry> mp_Map2;
		DMibActorEntriesOf(mp_Map) CEntry *mp_pCur = nullptr;
		DMibActorEntriesOf(mp_Map) TCVector<CEntry *> mp_Vector;
		CInner mp_Inner;
		CApp *mp_pOther = nullptr;

		void fp_UsePointer(DMibActorEntriesOf(mp_Map) CEntry *_pEntry);

		// (1) The closed list.
		void f_ClosedList(CApp &_Other)
		{
			auto Iter = mp_Map.f_GetIterator();
			Iter.f_Retarget(_Other.mp_Map);
			fp_UsePointer(Iter); // W: a const member function re-points it
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:18: warning: '_pEntry' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:18: warning: '_pEntry' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
			auto InLambda = mp_Map.f_GetIterator();
			[&] { InLambda.f_Retarget(_Other.mp_Map); }();
			fp_UsePointer(InLambda); // W: the same in a lambda called in place
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:18: warning: '_pEntry' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:18: warning: '_pEntry' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
			auto Keyed = mp_Map.f_GetIterator();
			(void)Keyed.f_GetKey();
			fp_UsePointer(Keyed); // C: an observer of the real iterator
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:18: warning: '_pEntry' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
			auto Measured = mp_Map.f_GetIterator();
			if (Measured.f_GetLen() > 1)
				fp_UsePointer(Measured); // C: an observer of the real iterator
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:19: warning: '_pEntry' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
			auto Observed = mp_Map.f_GetIterator();
			(void)Observed.f_GetKey();
			Observed = _Other.mp_Map.f_GetIterator();
			(void)Observed.f_GetLen();
			fp_UsePointer(Observed); // W: re-pointed between the observers
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:18: warning: '_pEntry' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:18: warning: '_pEntry' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
			auto Other = mp_Map.f_GetIterator();
			(void)Other.f_GetOther();
			fp_UsePointer(Other); // C, reported by both engines: a const member function that isn't on the list
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:18: warning: '_pEntry' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:18: warning: '_pEntry' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
			for (auto Listed = mp_Map.f_GetIterator(); Listed; ++Listed)
			{
				auto Copy = Listed.f_GetIterator();
				if (!(Copy == Listed))
					continue;
				fp_UsePointer(Listed.f_GetCurrent()); // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:19: warning: '_pEntry' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
				fp_UsePointer(Listed.operator ->()); // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:19: warning: '_pEntry' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
				fp_UsePointer(Copy); // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:19: warning: '_pEntry' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
			}
		}
		void f_Handles(CApp &_Other)
		{
			auto Mapping = mp_Map(1);
			mp_pCur = &Mapping.f_GetResult(); // C: what `*` gives (the real TCMapResult)
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:14: warning: 'mp_pCur' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
			auto Foreign = _Other.mp_Map(1);
			mp_pCur = &Foreign.f_GetResult(); // W: another object's Member
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:14: warning: 'mp_pCur' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:14: warning: 'mp_pCur' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
			auto Created = mp_Map(2);
			if (Created.f_WasCreated())
				mp_pCur = &*Created; // C: the handle's test
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:15: warning: 'mp_pCur' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
			auto Swapped = mp_Map(3);
			auto Theirs = _Other.mp_Map(3);
			fg_SwapHandles(Swapped, Theirs);
			if (Swapped.f_WasCreated())
				mp_pCur = &*Swapped; // W: swapped with another object's handle
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:15: warning: 'mp_pCur' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:15: warning: 'mp_pCur' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
		}

		// (2) A removal gives no iterator or handle.
		void f_Removal()
		{
			{
				auto Node = mp_Map.f_Extract(1);
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:17: warning: 'mp_Map' is declared to lose entries only in Destroy, but is changed here in 'f_{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:17: warning: 'mp_Map' is declared to lose entries only in Destroy, but is changed here in 'f_{{.*}}
				mp_pCur = &*Node; // W: the node left Member (the new engine had always accepted this form)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:15: warning: 'mp_pCur' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:15: warning: 'mp_pCur' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
			}
			{
				auto Node = mp_Map.f_Extract(2);
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:17: warning: 'mp_Map' is declared to lose entries only in Destroy, but is changed here in 'f_{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:17: warning: 'mp_Map' is declared to lose entries only in Destroy, but is changed here in 'f_{{.*}}
				mp_pCur = Node.operator ->(); // W: the same through ->
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:15: warning: 'mp_pCur' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:15: warning: 'mp_pCur' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
			}
			{
				auto Node = mp_Map.f_Extract(4);
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:17: warning: 'mp_Map' is declared to lose entries only in Destroy, but is changed here in 'f_{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:17: warning: 'mp_Map' is declared to lose entries only in Destroy, but is changed here in 'f_{{.*}}
				if (!Node.f_IsEmpty())
					mp_pCur = &*Node; // W: observed, still a node that left Member
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:16: warning: 'mp_pCur' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:16: warning: 'mp_pCur' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
			}
			auto Found = mp_Map.f_FindNode(3);
			mp_pCur = &*Found; // C: not a removal
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:14: warning: 'mp_pCur' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
		}

		// (3) Only of Member reached without a pointer member.
		void f_PointerPath()
		{
			for (auto Iter = mp_pOther->mp_Map.f_GetIterator(); Iter; ++Iter)
			{
				mp_pOther->mp_pCur = Iter; // W: the path is re-pointed in the loop
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:26: warning: 'mp_pCur' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:26: warning: 'mp_pCur' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
				mp_pOther = mp_pOther->mp_pOther;
			}
			auto Mapping = mp_pOther->mp_Map(1);
			mp_pOther = mp_pOther->mp_pOther;
			mp_pOther->mp_pCur = &*Mapping; // W: the path re-pointed after the handle was made
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:25: warning: 'mp_pCur' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:25: warning: 'mp_pCur' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
			auto Stays = mp_pOther->mp_Map.f_GetIterator();
			mp_pOther->mp_pCur = Stays; // C, reported by both engines: the credit is of the actor's own Member
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:25: warning: 'mp_pCur' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:25: warning: 'mp_pCur' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
		}
		void f_OwnPath()
		{
			for (auto Iter = mp_Map.f_GetIterator(); Iter; ++Iter)
				mp_pCur = Iter; // C: the actor's own Member
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:15: warning: 'mp_pCur' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
			for (auto Iter = mp_Inner.mp_Map.f_GetIterator(); Iter; ++Iter)
				mp_Inner.mp_pCur = Iter; // C: through a by-value member
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:24: warning: 'mp_pCur' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
			for (auto Iter = mp_BaseMap.f_GetIterator(); Iter; ++Iter)
				mp_pBaseCur = Iter; // C: a base's
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:19: warning: 'mp_pBaseCur' is declared to point to an entry of 'mp_BaseMap' (DMibActorEntries{{.*}}
			auto Mapping = mp_Inner.mp_Map(1);
			mp_Inner.mp_pCur = &*Mapping; // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:23: warning: 'mp_pCur' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
		}

		// (4) The twin is otherwise identical.
		void f_Twins()
		{
			mp_Vector.f_Insert(mp_pCur); // C: the real twin
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:4: warning: 'mp_pCur' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
			mp_Vector.f_Put(mp_pCur); // W: the twins' result types differ
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:20: warning: 'mp_pCur' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:4: warning: 'mp_pCur' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
			mp_Vector.f_Place(mp_pCur); // W: a template beside a non-template
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:22: warning: 'mp_pCur' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:4: warning: 'mp_pCur' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
			CEntry *pLocal = mp_Map.f_FindEqual(1);
			mp_Vector.f_Insert(pLocal);
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:23: warning: 'mp_Vector' is declared to hold entries of 'mp_Map' (DMibActorEntriesOf), but wh{{.*}}
			mp_pCur = pLocal; // C: a proven local given to the real twin
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:14: warning: 'mp_pCur' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
			CEntry *pPut = mp_Map.f_FindEqual(2);
			mp_Vector.f_Put(pPut);
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:20: warning: 'mp_Vector' is declared to hold entries of 'mp_Map' (DMibActorEntriesOf), but wh{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:20: warning: 'mp_Vector' is declared to hold entries of 'mp_Map' (DMibActorEntriesOf), but wh{{.*}}
			mp_pCur = pPut; // W: given to a non-const form with no twin, which wrote a foreign pointer
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:14: warning: 'mp_pCur' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:14: warning: 'mp_pCur' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
			CEntry *pPlaced = mp_Map.f_FindEqual(3);
			mp_Vector.f_Place(pPlaced);
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:22: warning: 'mp_Vector' is declared to hold entries of 'mp_Map' (DMibActorEntriesOf), but wh{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:22: warning: 'mp_Vector' is declared to hold entries of 'mp_Map' (DMibActorEntriesOf), but wh{{.*}}
			mp_pCur = pPlaced; // W: the same with the template
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:14: warning: 'mp_pCur' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:14: warning: 'mp_pCur' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
		}

		// (5) Where the phase rule allows removals from Member.
		DMibActorPhase(Destroy) void f_RemovalPhase(CApp &_Other)
		{
			{
				auto Iter = mp_Map.f_GetIterator();
				auto Copy = Iter.f_GetIterator();
				Iter.f_Remove();
				mp_pCur = Copy; // W: Copy's node was destroyed
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:15: warning: 'mp_pCur' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:15: warning: 'mp_pCur' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
			}
			{
				auto Iter = mp_Map.f_GetIterator();
				mp_Map.f_Clear();
				mp_pCur = Iter; // W: destroyed
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:15: warning: 'mp_pCur' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:15: warning: 'mp_pCur' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
			}
			{
				auto Iter = mp_Map.f_GetIterator();
				mp_Map = _Other.mp_Map;
				mp_pCur = Iter; // W: destroyed by the assignment
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:15: warning: 'mp_pCur' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:15: warning: 'mp_pCur' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
			}
			{
				auto Iter = mp_Map.f_GetIterator();
				(void)mp_Map.f_Extract(Iter.f_GetCurrent());
				mp_pCur = Iter; // W: extracted
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:15: warning: 'mp_pCur' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:15: warning: 'mp_pCur' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
			}
			{
				auto Iter = mp_Map.f_GetIterator();
				mp_Map2.f_ExtractAndInsert(mp_Map, Iter);
				mp_pCur = Iter; // W: the node is now another member's
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:15: warning: 'mp_pCur' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:15: warning: 'mp_pCur' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
			}
			{
				int const Id = 1;
				auto Mapping = mp_Map(Id);
				mp_Map.f_Clear();
				CEntry &Entry = Mapping;
				mp_pCur = &Entry; // W: the handle's conversion
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:15: warning: 'mp_pCur' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:15: warning: 'mp_pCur' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
			}
		}
		DMibActorPhase(Destroy) void f_RemovalPhaseCorrect()
		{
			for (auto Iter = mp_Map.f_GetIterator(); Iter; ++Iter)
				mp_pCur = Iter; // C, reported by both engines: no refinement credits where Member may lose entries
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:15: warning: 'mp_pCur' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:15: warning: 'mp_pCur' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
			int const Id = 2;
			auto Mapping = mp_Map(Id);
			mp_pCur = &*Mapping; // C: the handle's `*`, as the old engine has it
			mp_pCur = mp_Map.f_FindEqual(Id); // C: a lookup
		}
		DMibActorPhase(Destroy) void f_RemovalPhaseShared()
		{
			int const Id = 3;
			CEntry *pFound = mp_Map.f_FindEqual(Id);
			mp_Map.f_Clear();
			mp_pCur = pFound; // W, silent in both engines: the gap they share (a stated limit)
			auto Mapping = mp_Map(Id);
			mp_Map.f_Clear();
			mp_pCur = &*Mapping; // W, silent in both engines: the same through the handle's `*`
		}
	};
}
