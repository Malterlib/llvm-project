// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=NEW %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OLD %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: old}}" -- -I %S/Inputs

// Assignment 33, item 2 (CONTRACTS.md §2.3 "Usability on real actors", P2; the new engine only): the insert-or-find
// handle of the real TCMap (`TCMapResult<CUserData &>`, made only by the map: a private constructor and friends), once
// the map declares it as its own type (`using CMapResult = TCMapResult<CUserData &>;`, the framework edit), is an
// iterator of the owner (§3.3, "a type it declares that can be dereferenced"); and a CONVERSION function of an iterator
// or handle of Member to a pointer or reference to the element is a dereference, as `operator *` is (the real TCMap
// iterator has no `operator *`: `*Iter` is its conversion to `CUserData *` dereferenced). Only of Member's own
// iterators and handles (a declared owner); a collection annotated with DMibActorEntriesOf iterated so stays as it was
// (CONTRACTS.md §2.3, P4c).
// The wrong programs the caution existed for stay reported by both engines: a handle of another object's Member, of a
// local map, of a map that isn't Member; a handle class the map doesn't declare (any class can designate anything); a
// handle or iterator re-pointed, its address taken, given by non-const reference, made from another object's map.
#include "malterlib-actor-phase.h"
// A model collection's lookup or insertion: a part of the collection, read by its const view.
template <typename t_CResult, typename t_CObject> t_CResult fg_ModelResult(DMibReturnsPart() t_CObject const &_Object);

namespace NA33Handles
{
	struct CEntry { int m_Value = 0; };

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
		template <typename, typename> friend struct TCUndeclaredMap;
		TCMapResult(t_CReturn _Return, bool _bWasCreated);
		t_CReturn mp_Return;
		bool mp_bWasCreated;
	};

	// A handle class anything can make.
	struct CAnyHandle
	{
		CEntry *m_pEntry = nullptr;
		operator CEntry & ();
		CEntry &operator * ();
	};

	// As Malterlib_Container_Map.h with the framework edit (a declared owner: NodeStableContainers TCMap): the result of
	// operator () declared as the map's own type; the iterator with a conversion to the element and no operator *.
	template <typename t_CKey, typename t_CValue>
	struct TCMap
	{
		using CKey = t_CKey;
		using CValue = t_CValue;
		using value_type = t_CValue;
		using CMapResult = TCMapResult<t_CValue &>;
		using CAny = CAnyHandle; // a type the map declares that anyone can make
		struct CIterator
		{
			explicit operator bool () const;
			operator t_CValue * () const;
			t_CValue *operator -> () const;
			void operator ++ ();
			CIterator &operator = (TCMap &_Map);
		};
		template <typename tf_CKey>
		CMapResult operator () (tf_CKey &&_Key);
		template <typename tf_CKey>
		t_CValue *f_FindEqual(tf_CKey &&_Key);
		CIterator f_GetIterator();
		CAnyHandle f_GetAny() { return fg_ModelResult<CAnyHandle>(*this); }
	};

	// The same without the framework edit: the result type at namespace scope.
	template <typename t_CKey, typename t_CValue>
	struct TCUndeclaredMap
	{
		using value_type = t_CValue;
		template <typename tf_CKey>
		TCMapResult<t_CValue &> operator () (tf_CKey &&_Key);
	};

	void fg_Swap(TCMapResult<CEntry &> &_Left, TCMapResult<CEntry &> &_Right);
	void fg_Repoint(TCMap<int, CEntry>::CIterator &_Iter);
	struct CApp;
	void fg_Keep(TCMapResult<CEntry &> *_pMapping, CApp &_Other);

	struct CApp : NMib::NConcurrency::CPhaseActor
	{
		DMibActorEntries(Destroy) TCMap<int, CEntry> mp_ById;
		DMibActorEntries(Destroy) TCUndeclaredMap<int, CEntry> mp_Undeclared;
		TCMap<int, CEntry> mp_Unannotated;
		DMibActorEntriesOf(mp_ById) CEntry *mp_pCur = nullptr;
		DMibActorEntriesOf(mp_Undeclared) CEntry *mp_pUndeclared = nullptr;
		void fp_Use(DMibActorEntriesOf(mp_ById) CEntry &_Entry);
		void fp_UsePointer(DMibActorEntriesOf(mp_ById) CEntry *_pEntry);

		// The handle (P2).
		void f_Handles(int _Id)
		{
			auto Mapping = mp_ById(_Id);
			mp_pCur = &*Mapping; // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:14: warning: 'mp_pCur' is declared to point to an entry of 'mp_ById' (DMibActorEntriesOf), bu{{.*}}
			auto Created = mp_ById(_Id);
			if (Created.f_WasCreated())
				mp_pCur = &*Created; // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:15: warning: 'mp_pCur' is declared to point to an entry of 'mp_ById' (DMibActorEntriesOf), bu{{.*}}
			CEntry &Entry = mp_ById(_Id); // C
			mp_pCur = &Entry; // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:14: warning: 'mp_pCur' is declared to point to an entry of 'mp_ById' (DMibActorEntriesOf), bu{{.*}}
			fp_Use(mp_ById(_Id)); // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:11: warning: '_Entry' is declared to point to an entry of 'mp_ById' (DMibActorEntriesOf), but{{.*}}
			mp_pCur = &static_cast<CEntry &>(mp_ById(_Id)); // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:14: warning: 'mp_pCur' is declared to point to an entry of 'mp_ById' (DMibActorEntriesOf), bu{{.*}}
			auto Converted = mp_ById(_Id);
			CEntry &Again = Converted;
			fp_Use(Again); // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:11: warning: '_Entry' is declared to point to an entry of 'mp_ById' (DMibActorEntriesOf), but{{.*}}
		}
		void f_HandlesWrong(CApp &_Other, int _Id)
		{
			auto Mapping = _Other.mp_ById(_Id);
			mp_pCur = &*Mapping; // W: another object's Member
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:14: warning: 'mp_pCur' is declared to point to an entry of 'mp_ById' (DMibActorEntriesOf), bu{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:14: warning: 'mp_pCur' is declared to point to an entry of 'mp_ById' (DMibActorEntriesOf), bu{{.*}}
			CEntry &Entry = _Other.mp_ById(_Id);
			fp_Use(Entry); // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:11: warning: '_Entry' is declared to point to an entry of 'mp_ById' (DMibActorEntriesOf), but{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:11: warning: '_Entry' is declared to point to an entry of 'mp_ById' (DMibActorEntriesOf), but{{.*}}
			TCMap<int, CEntry> Local;
			CEntry &Made = Local(_Id);
			fp_Use(Made); // W: a local map
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:11: warning: '_Entry' is declared to point to an entry of 'mp_ById' (DMibActorEntriesOf), but{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:11: warning: '_Entry' is declared to point to an entry of 'mp_ById' (DMibActorEntriesOf), but{{.*}}
			CEntry &Unannotated = mp_Unannotated(_Id);
			fp_Use(Unannotated); // W: a map that isn't Member
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:11: warning: '_Entry' is declared to point to an entry of 'mp_ById' (DMibActorEntriesOf), but{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:11: warning: '_Entry' is declared to point to an entry of 'mp_ById' (DMibActorEntriesOf), but{{.*}}
			CEntry &Undeclared = mp_Undeclared(_Id);
			mp_pUndeclared = &Undeclared; // W: a handle the map doesn't declare
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:21: warning: 'mp_pUndeclared' is declared to point to an entry of 'mp_Undeclared' (DMibActorE{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:21: warning: 'mp_pUndeclared' is declared to point to an entry of 'mp_Undeclared' (DMibActorE{{.*}}
			CEntry &Any = mp_ById.f_GetAny();
			fp_Use(Any); // W: a handle class anyone can make
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:11: warning: '_Entry' is declared to point to an entry of 'mp_ById' (DMibActorEntriesOf), but{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:11: warning: '_Entry' is declared to point to an entry of 'mp_ById' (DMibActorEntriesOf), but{{.*}}
		}
		void f_HandlesConditional(CApp &_Other, int _Id)
		{
			auto Mapping = _Id ? mp_ById(_Id) : _Other.mp_ById(_Id);
			CEntry &Entry = Mapping;
			fp_Use(Entry); // W: maybe another object's
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:11: warning: '_Entry' is declared to point to an entry of 'mp_ById' (DMibActorEntriesOf), but{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:11: warning: '_Entry' is declared to point to an entry of 'mp_ById' (DMibActorEntriesOf), but{{.*}}
		}
		void f_HandlesSwapped(CApp &_Other, int _Id)
		{
			auto Mapping = mp_ById(_Id);
			auto OtherMapping = _Other.mp_ById(_Id);
			fg_Swap(Mapping, OtherMapping);
			CEntry &Entry = Mapping;
			fp_Use(Entry); // W: given by non-const reference
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:11: warning: '_Entry' is declared to point to an entry of 'mp_ById' (DMibActorEntriesOf), but{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:11: warning: '_Entry' is declared to point to an entry of 'mp_ById' (DMibActorEntriesOf), but{{.*}}
		}
		void f_HandlesMadeByUser(CEntry *_pForeign)
		{
			// The premise: a handle of the owner is one a call of Member made (the owner's trust is in what it
			// gives); one user code makes, of a type the map declares, is not.
			TCMap<int, CEntry>::CAny Made{_pForeign};
			CEntry &Entry = Made;
			fp_Use(Entry); // W: made by user code
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:11: warning: '_Entry' is declared to point to an entry of 'mp_ById' (DMibActorEntriesOf), but{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:11: warning: '_Entry' is declared to point to an entry of 'mp_ById' (DMibActorEntriesOf), but{{.*}}
		}
		void f_HandlesAddress(CApp &_Other, int _Id)
		{
			auto Mapping = mp_ById(_Id);
			fg_Keep(&Mapping, _Other);
			fp_Use(*Mapping); // W: its address taken
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:11: warning: '_Entry' is declared to point to an entry of 'mp_ById' (DMibActorEntriesOf), but{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:11: warning: '_Entry' is declared to point to an entry of 'mp_ById' (DMibActorEntriesOf), but{{.*}}
		}

		// The iterator's conversion to the element (P2's refinement, which P4a needs).
		void f_Iterators()
		{
			for (auto Iter = mp_ById.f_GetIterator(); Iter; ++Iter)
			{
				fp_Use(*Iter); // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:12: warning: '_Entry' is declared to point to an entry of 'mp_ById' (DMibActorEntriesOf), but{{.*}}
				fp_UsePointer(Iter); // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:19: warning: '_pEntry' is declared to point to an entry of 'mp_ById' (DMibActorEntriesOf), bu{{.*}}
				CEntry *pEntry = Iter;
				mp_pCur = pEntry; // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:15: warning: 'mp_pCur' is declared to point to an entry of 'mp_ById' (DMibActorEntriesOf), bu{{.*}}
			}
		}
		void f_IteratorsWrong(CApp &_Other, CEntry *_pForeign)
		{
			auto Iter = mp_ById.f_GetIterator();
			Iter = _Other.mp_ById.f_GetIterator();
			fp_Use(*Iter); // W: re-pointed
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:11: warning: '_Entry' is declared to point to an entry of 'mp_ById' (DMibActorEntriesOf), but{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:11: warning: '_Entry' is declared to point to an entry of 'mp_ById' (DMibActorEntriesOf), but{{.*}}
			auto Other = _Other.mp_ById.f_GetIterator();
			fp_UsePointer(Other); // W: another object's Member
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:18: warning: '_pEntry' is declared to point to an entry of 'mp_ById' (DMibActorEntriesOf), bu{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:18: warning: '_pEntry' is declared to point to an entry of 'mp_ById' (DMibActorEntriesOf), bu{{.*}}
			auto Unannotated = mp_Unannotated.f_GetIterator();
			fp_UsePointer(Unannotated); // W: a map that isn't Member
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:18: warning: '_pEntry' is declared to point to an entry of 'mp_ById' (DMibActorEntriesOf), bu{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:18: warning: '_pEntry' is declared to point to an entry of 'mp_ById' (DMibActorEntriesOf), bu{{.*}}
			auto Reset = mp_ById.f_GetIterator();
			Reset = _Other.mp_ById;
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:4: warning: 'mp_ById' is declared to lose entries only in Destroy, but is changed here in 'f{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:4: warning: 'mp_ById' is declared to lose entries only in Destroy, but is changed here in 'f{{.*}}
			fp_UsePointer(Reset); // W: re-pointed at another map
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:18: warning: '_pEntry' is declared to point to an entry of 'mp_ById' (DMibActorEntriesOf), bu{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:18: warning: '_pEntry' is declared to point to an entry of 'mp_ById' (DMibActorEntriesOf), bu{{.*}}
			auto Given = mp_ById.f_GetIterator();
			fg_Repoint(Given);
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:4: warning: 'mp_ById' is declared to lose entries only in Destroy, but is changed here in 'f{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:4: warning: 'mp_ById' is declared to lose entries only in Destroy, but is changed here in 'f{{.*}}
			fp_UsePointer(Given); // W: given by non-const reference
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:18: warning: '_pEntry' is declared to point to an entry of 'mp_ById' (DMibActorEntriesOf), bu{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:18: warning: '_pEntry' is declared to point to an entry of 'mp_ById' (DMibActorEntriesOf), bu{{.*}}
			auto Captured = mp_ById.f_GetIterator();
			[&] { Captured = _Other.mp_ById.f_GetIterator(); }();
			fp_UsePointer(Captured); // W: re-pointed in a lambda
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:18: warning: '_pEntry' is declared to point to an entry of 'mp_ById' (DMibActorEntriesOf), bu{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:18: warning: '_pEntry' is declared to point to an entry of 'mp_ById' (DMibActorEntriesOf), bu{{.*}}
		}
	};
}
