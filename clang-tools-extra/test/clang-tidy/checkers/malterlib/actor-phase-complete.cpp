// RUN: %check_clang_tidy -std=c++20-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

#include "malterlib-actor-phase.h"

// The phase rule made complete: every way a non-const view of a collection
// declared with DMibActorEntries can come to exist is followed to its end or
// reported where it is formed. Lines marked W must warn, C must stay clean.

struct CEntry
{
	int m_Value = 0;
};

template <typename t_CType>
void fg_Keep(t_CType &_Value);

// A collection whose member functions have bodies the check reads.
template <typename t_CKey, typename t_CValue>
struct TCBodyMap
{
	struct CIterator
	{
		explicit operator bool () const;
		CIterator &operator ++ ();
		void f_Remove();
	};
	// A view holding the map by reference.
	struct CView
	{
		CView(TCBodyMap &_Map) : mp_Map(_Map) {}
		CIterator f_GetIterator() { return mp_Map.f_GetIterator(); }
		void f_Drop() { mp_Map.f_Clear(); }
		int f_Count() { return mp_Map.f_GetLen(); }

		TCBodyMap &mp_Map;
	};

	CIterator f_GetIterator();
	void f_Clear();
	int f_GetLen() const;
	t_CValue *fp_Lookup(t_CKey const &_Key) const;

	// Only a const lookup.
	t_CValue *f_Find(t_CKey const &_Key) { return fp_Lookup(_Key); }
	// Changes only a count of its own.
	void f_Touch() { ++mp_nTouched; }
	// A view of it by value.
	CView f_View() & { return *this; }
	// Itself by reference.
	TCBodyMap &f_Self() { return *this; }
	// Removes through a view it makes, which no name tells.
	void f_ClearByView() { f_View().f_Drop(); }
	// Gives itself to what has no body.
	void f_GiveAway() { fg_Keep(*this); }
	// Has no body.
	void f_Opaque();

	int mp_nTouched = 0;
};

// F1: the non-const member functions of the collection that no name list
// classifies: a view of it, itself, or harmless by the lists. A user's
// collection class (TCBodyMap, which no list names) can't be declared
// DMibActorEntries: a misuse at the declaration, crediting nothing
// (Assignment 56), so its calls below are no longer judged.
struct CViews : CPhaseActor
{
	DMibActorEntries(Destroy) TCMap<CStr, CEntry> mp_Map;
	DMibActorEntries(Destroy) TCBodyMap<CStr, CEntry> mp_Body;
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'mp_Body' is declared DMibActorEntries, but its type, 'TCBodyM{{.*}}

	void f_A14() // W
	{
		auto It = mp_Map.f_Entries().f_GetIterator();
		It.f_Remove();
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Map' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without the authority of those phases on its own object (names rule N1a)
	}
	void f_A15() // W
	{
		mp_Map.f_Keys().f_GetIterator().f_Remove();
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Map' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without the authority of those phases on its own object (names rule N1a)
	}
	void f_A16() // W
	{
		auto Entries = mp_Map.f_Entries();
		for (auto It = Entries.f_GetIterator(); It;)
			It.f_Remove();
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_Map' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without the authority of those phases on its own object (names rule N1a)
	}
	void f_ViewRead() // C
	{
		for (auto It = mp_Map.f_Entries().f_GetIterator(); It; ++It)
			(void)*It;
	}
	void f_ConstView() // C
	{
		auto Entries = static_cast<TCMap<CStr, CEntry> const &>(mp_Map).f_Entries();
		(void)Entries;
	}
	void f_Find() // C
	{
		(void)mp_Body.f_Find("a");
	}
	void f_Touch() // C
	{
		mp_Body.f_Touch();
	}
	void f_ViewDrop() // C (mp_Body is a misuse, Assignment 56)
	{
		mp_Body.f_View().f_Drop();
	}
	void f_ViewCount() // C
	{
		(void)mp_Body.f_View().f_Count();
	}
	void f_Self() // C (mp_Body is a misuse, Assignment 56)
	{
		mp_Body.f_Self().f_Clear();
	}
	void f_SelfRead() // C
	{
		(void)mp_Body.f_Self().f_GetLen();
	}
	void f_ClearByView() // C (mp_Body is a misuse, Assignment 56)
	{
		mp_Body.f_ClearByView();
	}
	void f_GiveAway() // C (mp_Body is a misuse, Assignment 56)
	{
		mp_Body.f_GiveAway();
	}
	void f_Opaque() // C (mp_Body is a misuse, Assignment 56)
	{
		mp_Body.f_Opaque();
	}
	DMibActorPhase(Destroy) void f_DestroyView() // C
	{
		auto It = mp_Map.f_Entries().f_GetIterator();
		It.f_Remove();
		mp_Body.f_View().f_Drop();
	}
	DMibActorPhase(Destroy) void f_DestroyOpaque() // C (as above)
	{
		mp_Body.f_Opaque();
	}
};

// F2: a local alias declared inside a generic or template lambda is followed
// in the body it belongs to, the instantiated call operator's.
TCFuture<int> fg_OtherWork();
struct CGenericLambdas : CPhaseActor
{
	DMibActorEntries(Destroy) TCMap<CStr, CEntry> mp_Map;

	void f_L01() // W
	{
		[&](auto) { auto It = mp_Map.f_GetIterator(); It.f_Remove(); }(0);
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'mp_Map' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without the authority of those phases on its own object (names rule N1a)
	}
	void f_L02() // W
	{
		[&](auto) { auto &r = mp_Map; r.f_Clear(); }(0);
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'mp_Map' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	}
	void f_L03() // W
	{
		[&](auto) { auto *p = &mp_Map; p->f_Clear(); }(0);
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'mp_Map' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	}
	void f_L05() // W
	{
		[&](auto) { auto Copy = mp_Map.f_GetIterator(); auto It = Copy; It.f_Remove(); }(0);
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: 'mp_Map' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without the authority of those phases on its own object (names rule N1a)
	}
	void f_L06() // W
	{
		[&](auto) { for (auto It = mp_Map.f_GetIterator(); It;) It.f_Remove(); }(0);
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: 'mp_Map' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without the authority of those phases on its own object (names rule N1a)
	}
	void f_L09() // W
	{
		auto fRemove = [this](auto _Key) { auto It = mp_Map.f_GetIterator(_Key); if (It) It.f_Remove(); };
// CHECK-MESSAGES: :[[@LINE-1]]:84: warning: 'mp_Map' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without the authority of those phases on its own object (names rule N1a)
		fRemove(CStr("a"));
	}
	TCFuture<int> f_L11() // W
	{
		co_await fg_OtherWork();
		[&](auto) { auto It = mp_Map.f_GetIterator(); It.f_Remove(); }(0);
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'mp_Map' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without the authority of those phases on its own object (names rule N1a)
		co_return 0;
	}
	void f_L12() // W
	{
		[&]<typename t_CType>(t_CType) { auto It = mp_Map.f_GetIterator(); It.f_Remove(); }(0);
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: 'mp_Map' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without the authority of those phases on its own object (names rule N1a)
	}
	void f_ViewInGeneric() // W
	{
		[&](auto) { auto Entries = mp_Map.f_Entries(); Entries.f_GetIterator().f_Remove(); }(0);
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'mp_Map' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without the authority of those phases on its own object (names rule N1a)
	}
	void f_ReadInGeneric() // C
	{
		[&](auto) { auto &r = mp_Map; (void)r.f_FindEqual("a"); for (auto It = r.f_GetIterator(); It; ++It) (void)*It; }(0);
	}
	DMibActorPhase(Destroy) void f_GenericInDestroy() // C
	{
		[&](auto) { auto &r = mp_Map; r.f_Clear(); auto It = mp_Map.f_GetIterator(); It.f_Remove(); }(0);
	}
	// Never called, so never instantiated: its body never runs and isn't
	// checked (a stated limit), also what doesn't depend on its parameter.
	void f_NeverCalled() // C
	{
		auto fNever = [&](auto &_Map) { _Map.f_Clear(); mp_Map.f_Clear(); };
		(void)fNever;
	}
};

// F4: a phase annotation is read from the first declaration, which every
// caller sees, for the body too; one on a later declaration that isn't on the
// first, or differs from it, is a misuse reported there.
struct CLater : CPhaseActor
{
	DMibActorEntries(Destroy) TCMap<CStr, CEntry> mp_Map;

	void f_Prune();
	DMibActorPhase(StopApp) void f_Conflict();
	DMibActorPhase(Destroy) void f_Same();
	DMibActorPhase(Destroy) void f_FirstOnly();
	TCFuture<COnResumeScope> f_LaterGuard() const;
	void f_Caller();
	DMibActorPhase(StopApp) void f_StopCaller();
};
DMibActorPhase(Destroy) void CLater::f_Prune() // W (the annotation, and the removal)
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'f_Prune' is declared DMibActorPhase(Destroy) here, but not {{.*}}
{
	mp_Map.f_Clear();
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: 'mp_Map' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
}
DMibActorPhase(Destroy) void CLater::f_Conflict() // W (the annotation, and the removal)
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'f_Conflict' is declared DMibActorPhase(Destroy) here, but D{{.*}}
{
	mp_Map.f_Clear();
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: 'mp_Map' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
}
DMibActorPhase(Destroy) void CLater::f_Same() // C
{
	mp_Map.f_Clear();
}
void CLater::f_FirstOnly() // C
{
	mp_Map.f_Clear();
}
DMibActorPhaseGuard(Destroy) TCFuture<COnResumeScope> CLater::f_LaterGuard() const // W
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: 'f_LaterGuard' is declared DMibActorPhaseGuard(Destroy) here{{.*}}
{
	return f_CheckDestroyedOnResume();
}
void CLater::f_Caller() // C
{
	f_Prune();
}
void CLater::f_StopCaller() // C
{
	f_Conflict();
}

// F6 / N1: a non-const pointer or reference to the collection kept, by a
// constructor or a default member initializer, where it outlives it is
// reported where it is formed, as in a normal function; unless what keeps it
// is a member declared to lose entries in the same phases, whose own uses are
// checked.
struct CInner
{
	TCMap<CStr, CEntry> *m_pMap = nullptr;
};
struct CRefHolder
{
	TCMap<CStr, CEntry> &m_Map;
};
struct CKeeper
{
	CKeeper(TCMap<CStr, CEntry> &_Map);
};
struct CAliases : CPhaseActor
{
	DMibActorEntries(Destroy) TCMap<CStr, CEntry> mp_Map;
	TCMap<CStr, CEntry> &mr_Alias = mp_Map; // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'mp_Map' is declared to lose entries only in Destroy, but it is stored here into the member 'mr_Alias', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	TCMap<CStr, CEntry> *mp_pAlias = &mp_Map; // W
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'mp_Map' is declared to lose entries only in Destroy, but it is stored here into the member 'mp_pAlias', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	CRefHolder mp_RefHolder{mp_Map}; // W
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'mp_Map' is declared to lose entries only in Destroy, but it is stored here into the member 'm_Map', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	TCMap<CStr, CEntry> &mr_Init;
	TCMap<CStr, CEntry> *mp_pInit;
	TCMap<CStr, CEntry> *mp_pBody = nullptr;
	CInner mp_Inner;
	CInner mp_Inners[2];
	DMibActorEntries(Destroy) TCMap<CStr, CEntry> &mr_Followed = mp_Map; // C
	DMibActorEntries(Destroy) TCMap<CStr, CEntry> *mp_pFollowed = nullptr;
	TCMap<CStr, CEntry> const &mr_Const = mp_Map; // C

	CAliases()
		: mr_Init(mp_Map) // W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'mp_Map' is declared to lose entries only in Destroy, but it is stored here into the member 'mr_Init', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		, mp_pInit(&mp_Map) // W
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'mp_Map' is declared to lose entries only in Destroy, but it is stored here into the member 'mp_pInit', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	{
		mp_pBody = &mp_Map; // W
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'mp_Map' is declared to lose entries only in Destroy, but it is stored here into 'mp_pBody', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		mp_Inner.m_pMap = &mp_Map; // W
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'mp_Map' is declared to lose entries only in Destroy, but it is stored here into 'm_pMap', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		mp_Inners[0].m_pMap = &mp_Map; // W
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'mp_Map' is declared to lose entries only in Destroy, but it is stored here into 'm_pMap', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		CKeeper Keeper(mp_Map); // W
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'mp_Map' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'CKeeper', whose parameter '_Map', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		mp_pFollowed = &mp_Map; // C
		auto *pLocal = &mp_Map; // C
		pLocal->f_Clear(); // C
	}
	void f_H01() // C (the binding is reported)
	{
		mr_Alias.f_Clear();
	}
	void f_H02() // C (the binding is reported)
	{
		(void)mp_pAlias->f_FindEqual("a");
	}
	void f_Followed() // W
	{
		mr_Followed.f_Clear();
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mr_Followed' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		mp_pFollowed->f_Clear();
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_pFollowed' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	}
	void f_Normal() // W (as before)
	{
		mp_pBody = &mp_Map;
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'mp_Map' is declared to lose entries only in Destroy, but it is stored here into 'mp_pBody', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	}
};

// F3: ending the pimpl struct that holds the collection, through the pointer
// that owns it, is a removal, also when it derives from CActorInternal (it is
// the actor's own state, not another actor); in the destructor and in a
// function of the phases it is allowed.
struct CPimpl : CPhaseActor
{
	struct CInternal : NMib::NConcurrency::CActorInternal
	{
		DMibActorEntries(Destroy) TCMap<CStr, CEntry> m_Items;
	};
	NMib::NStorage::TCSharedPointer<CInternal> mp_pInternal;

	void f_Q04() // W
	{
		mp_pInternal.f_Clear();
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is ended by its owner's reset here without the authority of those phases on its own object (names rule N2)
	}
	void f_Q06() // W
	{
		(void)mp_pInternal.f_Detach();
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is ended by its owner's reset here without the authority of those phases on its own object (names rule N2)
	}
	void f_Q07() // W
	{
		mp_pInternal = NMib::NStorage::TCSharedPointer<CInternal>();
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is ended by its owner's reset here without the authority of those phases on its own object (names rule N2)
	}
	// The model's shared pointer has no move constructor, so this copies; the
	// real one's move is followed (the audit's Q08 on the real headers).
	void f_Q08() // C
	{
		auto pOld = fg_Move(mp_pInternal);
	}
	void f_Q09() // W
	{
		mp_pInternal->m_Items.f_Clear();
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	}
	void f_Read() // C
	{
		(void)mp_pInternal->m_Items.f_FindEqual("a");
	}
	void f_Q02() // W
	{
		mp_pInternal->~CInternal();
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is ended here without the authority of those phases on its own object (names rule N2)
	}
	DMibActorPhase(Destroy) void f_DestroyReset() // C
	{
		mp_pInternal.f_Clear();
	}
	~CPimpl() // C
	{
		mp_pInternal.f_Clear();
	}
};
