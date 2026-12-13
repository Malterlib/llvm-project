// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: off}}" -- -I %S/Inputs -fblocks
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=ON %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: on}}" -- -I %S/Inputs -fblocks
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=UNION %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: union}}" -- -I %S/Inputs -fblocks
// RUN: clang-tidy --checks='-*,malterlib-actor-phase' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: reasons}}" %S/mal250-round331-entries.cpp -- -std=c++23 -I %S/Inputs 2>/dev/null | FileCheck %s --check-prefix=NY19

// The verdicts decided for malterlib-actor-phase's collections (the definition's rewrite, definition-rewrite-1
// APPLY.md's list NY1 to NY21, and the decisions of the log after it), each pinned at what the check does today in
// the three modes of DebugPhaseRows: off (the walk, the default), on (the phase rows, the candidate for the default)
// and union. An item the rows already do has its ordinary pins. An item still open says so in a FIXME with the
// decided verdict: building it changes a pin here, which then must be updated. Where only the walk (off) differs from
// a verdict the rows have, the line says so; the walk goes with its option.

// FIXME(NY19): decided: TypelessPlace's silence has a proof, or the line reports.
// NY19: silent-reason {{.*}}mal250-round331-entries.cpp:32:3 TypelessPlace
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
using CMap = TCMap<CStr, int>;
TCFuture<int> fg_Work();

template <typename t_CType>
struct TCUniquePointer
{
	t_CType *operator -> () const;
	t_CType &operator * () const;
	void f_Clear();
};

namespace NNY1
{
	struct CTaker { virtual void f_Take(CMap &_Items); };
	CTaker *g_pTaker;
	struct CApp : CPhaseActor
	{
		DMibActorEntries(Destroy) CMap mp_Items;
		CApp()
		{
			// NY1: code that isn't known given the collection in a constructor: given away (the rows; the walk is silent).
			g_pTaker->f_Take(mp_Items); // NY1
// CHECK-MESSAGES-ON: :[[@LINE-1]]:4: warning: 'mp_Items' is given away here where the check can't follow i{{.*}}
// CHECK-MESSAGES-UNION: :[[@LINE-2]]:4: warning: 'mp_Items' is given away here where the check can't follow i{{.*}}
		}
		DMibActorPhase(Destroy) TCFuture<int> fp_Destroy() override
		{
			// NY2: the same in a function of the phases: given away (the rows; the walk is silent).
			g_pTaker->f_Take(mp_Items); // NY2
// CHECK-MESSAGES-ON: :[[@LINE-1]]:4: warning: 'mp_Items' is given away here where the check can't follow i{{.*}}
// CHECK-MESSAGES-UNION: :[[@LINE-2]]:4: warning: 'mp_Items' is given away here where the check can't follow i{{.*}}
			co_return 0;
		}
	};
}

namespace NNY3
{
	void fg_FillPtrRef(CMap *&&_pItems);
	void fg_FillPtrConstRef(CMap *const &_pItems);
	template <typename t_CValue> void fg_Keep(t_CValue &&_Value);
	void fg_KeepIterator(CMap::CIterator _It);
	struct CApp : CPhaseActor
	{
		DMibActorEntries(Destroy) CMap mp_Items;
		CApp()
		{
			// FIXME(NY3): decided: a pointer given by T *&&, T *const & or to fg_Keep(T &&) in a constructor: given away.
			fg_FillPtrRef(&mp_Items); // NY3 a
			fg_FillPtrConstRef(&mp_Items); // NY3 b
			fg_Keep(&mp_Items); // NY3 c
			// NY4: an iterator given by value in a constructor: given away (the rows; the walk is silent).
			fg_KeepIterator(mp_Items.f_GetIterator()); // NY4
// CHECK-MESSAGES-ON: :[[@LINE-1]]:4: warning: 'mp_Items' is given away here where the check can't follow i{{.*}}
// CHECK-MESSAGES-UNION: :[[@LINE-2]]:4: warning: 'mp_Items' is given away here where the check can't follow i{{.*}}
		}
	};
}

namespace NNY5
{
	struct CApp : CPhaseActor
	{
		DMibActorEntries(Destroy) CMap mp_Subscriptions;
		CMap::CIterator mp_iKept;
		DMibActorPhase(Destroy) TCFuture<int> fp_Destroy() override
		{
			mp_iKept = mp_Subscriptions.f_GetIterator();
			co_return 0;
		}
		void f_RemoveKept()
		{
			// FIXME(NY5): decided: a removal through a kept iterator whose collection can't be told, outside the member's phases: reported (C2, to be measured on the real tree first).
			mp_iKept.f_Remove(); // NY5
		}
	};
}

namespace NNY6
{
	struct CApp : CPhaseActor
	{
		DMibActorEntries(Destroy, Owner) CMap mp_Uploads;
		TCFuture<int> f_Upload()
		{
			auto const ID = fg_RandomID(mp_Uploads);
			mp_Uploads[ID];
			int *p = nullptr;
			auto OnResume = co_await fg_OnResume([&]() -> CExceptionPointer { p = mp_Uploads.f_FindEqual(ID); return {}; });
			co_await fg_Work();
			// NY6: a fresh key read by a by-reference capture keeps the Owner credit: silent.
			mp_Uploads.f_Remove(ID); // NY6
			co_return 0;
		}
	};
}

namespace NNY7
{
	struct CServerApp : CPhaseActor
	{
		DMibActorEntries(Destroy, Owner) CMap mp_Jobs;
		struct CServer
		{
			DMibDelegatedActorImplementation(CServerApp);
			TCFuture<int> f_Run();
		};
		struct CInternal : CActorInternal
		{
			CServerApp *m_pThis = nullptr;
			TCFuture<int> f_Run();
		};
	};
	TCFuture<int> CServerApp::CServer::f_Run()
	{
		auto ID = fg_RandomID(m_pThis->mp_Jobs);
		m_pThis->mp_Jobs[ID];
		co_await fg_Work();
		// NY7: the own object's pointer keeps its identity across a suspension: silent.
		m_pThis->mp_Jobs.f_Remove(ID); // NY7 a
		co_return 0;
	}
	TCFuture<int> CServerApp::CInternal::f_Run()
	{
		auto ID = fg_RandomID(m_pThis->mp_Jobs);
		m_pThis->mp_Jobs[ID];
		co_await fg_Work();
		m_pThis->mp_Jobs.f_Remove(ID); // NY7 b
		co_return 0;
	}
}

namespace NNY8
{
	struct CState { DMibActorEntries(Destroy) CMap m_Items; };
	struct CApp : CPhaseActor
	{
		DMibActorEntries(Destroy) CMap mp_Items;
		CState mp_State;
		CState *mp_pCurrent = nullptr;
		// NY8: the union shows the rows' report beside the walk's on one line.
		void f_Line() { mp_Items.f_Clear(); auto fKeep = [this] { mp_pCurrent = &mp_State; }; fKeep(); } // NY8
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:19: warning: 'mp_Items' is declared to lose entries only in Destroy, but{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:19: warning: 'mp_Items' is declared to lose entries only in Destroy, but{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-3]]:61: warning: 'm_Items' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-UNION: :[[@LINE-4]]:19: warning: 'mp_Items' is declared to lose entries only in Destroy, but{{.*}}
// CHECK-MESSAGES-UNION: :[[@LINE-5]]:61: warning: 'm_Items' is declared to lose entries only in Destroy, but i{{.*}}
	};
}

namespace NNY9
{
	struct CE { int m_V; };
	struct CI
	{
		TCMap<int, CE> m_Map;
		union
		{
			DMibActorEntryCleared(m_Map) CE *m_pEntry;
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:37: warning: 'm_pEntry' is declared to be cleared with the entry of 'm_Ma{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:37: warning: 'm_pEntry' is declared to be cleared with the entry of 'm_Ma{{.*}}
// CHECK-MESSAGES-UNION: :[[@LINE-3]]:37: warning: 'm_pEntry' is declared to be cleared with the entry of 'm_Ma{{.*}}
			long m_Bits;
		};
	};
	void fg_Union(CI &I)
	{
		I.m_pEntry = nullptr;
		I.m_Bits = 8;
		// FIXME(NY9): decided: a store into another member of the pointer's union disturbs: reported (needs the anonymous union's pointer credited: a decision of its own).
		I.m_Map.f_Remove(1); // NY9
	}
}

namespace NNY10
{
	struct CH { DMibActorEntries(Destroy) CMap m_M; };
	template <class t_CType> void fg_ResetT(t_CType &_V) { _V = {}; }
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:57: warning: 'm_M' is declared to lose entries only in Destroy, but is ch{{.*}}
// CHECK-MESSAGES-UNION: :[[@LINE-2]]:57: warning: 'm_M' is declared to lose entries only in Destroy, but is ch{{.*}}
	void (*g_pfTake)(CH &) = &fg_ResetT<CH>;
	struct CVirtualTaker { virtual void f_Take(CH &_H); };
	CVirtualTaker *g_pVirtualTaker;
	struct CApp : CPhaseActor
	{
		CH mp_H;
		CApp *mp_pOther = nullptr;
		void f_Loaded()
		{
			// NY10: a holder reached through a loaded pointer, given to generic or unknown code: given away at the call (the rows; the walk is silent here and reports in fg_ResetT's body: NY12).
			g_pfTake(mp_pOther->mp_H); // NY10 a
// CHECK-MESSAGES-ON: :[[@LINE-1]]:4: warning: 'm_M' is given away here where the check can't follow it, so{{.*}}
// CHECK-MESSAGES-UNION: :[[@LINE-2]]:4: warning: 'm_M' is given away here where the check can't follow it, so{{.*}}
			g_pVirtualTaker->f_Take(mp_pOther->mp_H); // NY10 b
// CHECK-MESSAGES-ON: :[[@LINE-1]]:4: warning: 'm_M' is given away here where the check can't follow it, so{{.*}}
// CHECK-MESSAGES-UNION: :[[@LINE-2]]:4: warning: 'm_M' is given away here where the check can't follow it, so{{.*}}
		}
	};
}

namespace NNY11
{
	struct CH { DMibActorEntries(Destroy) CMap m_M; };
	template <typename t_CType> void g_Reset(t_CType &_V) { _V = {}; } // NY12 body
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:58: warning: 'm_M' is declared to lose entries only in Destroy, but is ch{{.*}}
// CHECK-MESSAGES-UNION: :[[@LINE-2]]:58: warning: 'm_M' is declared to lose entries only in Destroy, but is ch{{.*}}
	struct CApp : CPhaseActor
	{
		CH mp_H;
		DMibActorPhase(Destroy) TCFuture<int> fp_Destroy() override
		{
			auto fReset = [](auto &_V) { _V = {}; }; // NY11 body
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:33: warning: 'm_M' is declared to lose entries only in Destroy, but is ch{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:33: warning: 'm_M' is declared to lose entries only in Destroy, but is ch{{.*}}
// CHECK-MESSAGES-UNION: :[[@LINE-3]]:33: warning: 'm_M' is declared to lose entries only in Destroy, but is ch{{.*}}
			// FIXME(NY11): decided: a local generic lambda on the own holder in a function of the phases is allowed; its body isn't judged.
			fReset(mp_H); // NY11
			// NY12: generic code's body isn't judged for a holder that entered it generically (the rows). FIXME(NY12): decided: the union shows the walk's report in the body (g_Reset above, fg_ResetT in NY10).
			g_Reset(mp_H); // NY12
			co_return 0;
		}
	};
}

namespace NNY15
{
	struct CCleanupState { CStr m_ID; };
	struct CApp : CPhaseActor
	{
		DMibActorEntries(Destroy, Owner) CMap mp_Transfers;
		DMibActorEntries(Destroy, Owner) CMap mp_Owned;
		void f_Transfer()
		{
			CCleanupState State{fg_RandomID(mp_Transfers)};
			mp_Transfers[State.m_ID];
			// NY15: a fresh key copied into a followed local struct member is an unchanged copy (the rows). FIXME(NY15): decided: silent; the union shows the walk's report.
			mp_Transfers.f_Remove(State.m_ID); // NY15
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:4: warning: 'mp_Transfers' is declared to lose entries only in Destroy a{{.*}}
// CHECK-MESSAGES-UNION: :[[@LINE-2]]:4: warning: 'mp_Transfers' is declared to lose entries only in Destroy a{{.*}}
		}
		void f_NeverAdded()
		{
			auto ID = fg_RandomID(mp_Owned);
			// NY16: a fresh key never added: reported, also by the rows.
			mp_Owned.f_Remove(ID); // NY16
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:4: warning: 'mp_Owned' is declared to lose entries only in Destroy and O{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:4: warning: 'mp_Owned' is declared to lose entries only in Destroy and O{{.*}}
// CHECK-MESSAGES-UNION: :[[@LINE-3]]:4: warning: 'mp_Owned' is declared to lose entries only in Destroy and O{{.*}}
		}
	};
}

namespace NNY17
{
	void fg_Process(CMap::CIterator _It);
	struct CApp : CPhaseActor
	{
		DMibActorEntries(Destroy) CMap mp_Requests;
		void f_Walk()
		{
			// NY17: a non-const iterator given to a function without a body: a change where given, also by the rows.
			fg_Process(mp_Requests.f_GetIterator()); // NY17
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:4: warning: 'mp_Requests' is declared to lose entries only in Destroy, b{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:4: warning: 'mp_Requests' is declared to lose entries only in Destroy, b{{.*}}
// CHECK-MESSAGES-UNION: :[[@LINE-3]]:4: warning: 'mp_Requests' is declared to lose entries only in Destroy, b{{.*}}
		}
	};
}

namespace NNY18
{
#define DA79P4(n) CMap *m_p##n##0, *m_p##n##1, *m_p##n##2, *m_p##n##3;
#define DA79P16(n) DA79P4(n##0) DA79P4(n##1) DA79P4(n##2) DA79P4(n##3)
#define DA79P64(n) DA79P16(n##0) DA79P16(n##1) DA79P16(n##2) DA79P16(n##3)
	struct CLarge
	{
		DA79P64(a) DA79P64(b) DA79P64(c) DA79P64(d)
		CMap *m_pLast;
	};
	struct CApp : CPhaseActor
	{
		DMibActorEntries(Destroy) CMap mp_Items;
		CApp()
		{
			CLarge Large{};
			// FIXME(NY18): decided: an object too large for the solver's cells is "not analysed", said at the function (this shape is reported as given away by the keeping, H2).
			Large.m_pLast = &mp_Items; // NY18
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:20: warning: 'mp_Items' is given away here where the check can't follow i{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:4: warning: 'mp_Items' is given away here where the check can't follow i{{.*}}
// CHECK-MESSAGES-UNION: :[[@LINE-3]]:20: warning: 'mp_Items' is given away here where the check can't follow i{{.*}}
			(void)Large;
		}
	};
}

namespace NNY20
{
	template <typename t_CValue> void fg_KeepBlock(t_CValue _Value);
	struct CApp : CPhaseActor
	{
		DMibActorEntries(Destroy) CMap mp_Items;
		DMibActorPhase(Destroy) TCFuture<int> fp_Destroy() override
		{
			// NY20: an Objective-C block made in a function of the phases is in the phases: silent.
			void (^fClear)() = ^{ mp_Items.f_Clear(); }; // NY20
			fg_KeepBlock(fClear);
			co_return 0;
		}
	};
}

namespace NNY21
{
	struct CApp : CPhaseActor
	{
		DMibActorEntries(Destroy) CMap mp_Items;
		bool mp_bA = false;
		DMibActorPhase(Destroy) TCFuture<int> fp_Destroy() override
		{
			int *(CMap::*pfMake)() = &CMap::begin;
			if (mp_bA)
				pfMake = &CMap::end;
			// NY21: a member function of the collection called through a pointer that can be more than one function: given away, also in a function of the phases (the rows; the walk is silent).
			(void)(mp_Items.*pfMake)(); // NY21
// CHECK-MESSAGES-ON: :[[@LINE-1]]:10: warning: 'mp_Items' is given away here where the check can't follow i{{.*}}
// CHECK-MESSAGES-UNION: :[[@LINE-2]]:10: warning: 'mp_Items' is given away here where the check can't follow i{{.*}}
			co_return 0;
		}
	};
}

// The decisions of the log after the rewrite.
namespace NU1
{
	struct CApp : CPhaseActor
	{
		DMibActorEntries(Destroy) CMap mp_Items;
		CApp()
		{
			// U1: the address converted in a constructor: given away; in a function of the phases: allowed.
			(void)reinterpret_cast<unsigned long>(&mp_Items); // U1 constructor
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:42: warning: 'mp_Items' is given away here where the check can't follow i{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:10: warning: 'mp_Items' is given away here where the check can't follow i{{.*}}
// CHECK-MESSAGES-UNION: :[[@LINE-3]]:42: warning: 'mp_Items' is given away here where the check can't follow i{{.*}}
		}
		DMibActorPhase(Destroy) TCFuture<int> fp_Destroy() override
		{
			(void)reinterpret_cast<unsigned long>(&mp_Items); // U1 phase
			co_return 0;
		}
	};
}

namespace NU4
{
	struct CTaker { virtual void f_Take(CMap &_Items); };
	CTaker *g_pTaker;
	CMap &fg_IdBodiless(CMap &_Items);
	struct CApp : CPhaseActor
	{
		DMibActorEntries(Destroy) CMap mp_Items;
		DMibActorPhase(Destroy) TCFuture<int> fp_Destroy() override
		{
			// U4: what a function without a body gives back may be the view it was given: given away to unknown code (the rows; the walk is silent).
			g_pTaker->f_Take(fg_IdBodiless(mp_Items)); // U4
// CHECK-MESSAGES-ON: :[[@LINE-1]]:4: warning: 'mp_Items' is given away here where the check can't follow i{{.*}}
// CHECK-MESSAGES-UNION: :[[@LINE-2]]:4: warning: 'mp_Items' is given away here where the check can't follow i{{.*}}
			co_return 0;
		}
	};
}

namespace NF1
{
	struct CApp : CPhaseActor
	{
		DMibActorEntries(Destroy) CMap mp_Items;
		void f_Store()
		{
			CMap *pItems = nullptr;
			// FIXME(F1): decided: a closure's store into a local it captured by reference is the maker's own store: followed, then only read: silent.
			auto fSet = [&] { pItems = &mp_Items; }; // F1
// CHECK-MESSAGES-ON: :[[@LINE-1]]:22: warning: 'mp_Items' is declared to lose entries only in Destroy, but{{.*}}
// CHECK-MESSAGES-UNION: :[[@LINE-2]]:22: warning: 'mp_Items' is declared to lose entries only in Destroy, but{{.*}}
			fSet();
			(void)pItems->f_FindEqual("a");
		}
	};
}

namespace NCaptured
{
	struct CApp : CPhaseActor
	{
		DMibActorEntries(Destroy) CMap mp_Items;
		TCFunction<void ()> mp_fLater;
		void f_CaptureIterator()
		{
			auto It = mp_Items.f_GetIterator();
			// FIXME(captured-classes): decided: a handle captured by copy is followed into the closure's body, which only reads: silent.
			mp_fLater = [It] { (void)*It; }; // captured class
// CHECK-MESSAGES-ON: :[[@LINE-1]]:17: warning: 'mp_Items' is given away here where the check can't follow i{{.*}}
// CHECK-MESSAGES-UNION: :[[@LINE-2]]:17: warning: 'mp_Items' is given away here where the check can't follow i{{.*}}
		}
		void f_InitCaptureByReference()
		{
			// FIXME(init-captures): decided: an init-capture by reference is followed into the closure's body, which only reads: silent.
			mp_fLater = [&rItems = mp_Items] { (void)rItems.f_FindEqual("a"); }; // init-capture by reference
// CHECK-MESSAGES-ON: :[[@LINE-1]]:27: warning: 'mp_Items' is declared to lose entries only in Destroy, but{{.*}}
// CHECK-MESSAGES-UNION: :[[@LINE-2]]:27: warning: 'mp_Items' is declared to lose entries only in Destroy, but{{.*}}
		}
	};
}

namespace NDesign1
{
	struct CApp : CPhaseActor
	{
		struct CInternal : CActorInternal
		{
			DMibActorEntries(Destroy, Owner) CMap m_Owned;
		};
		TCUniquePointer<CInternal> mp_pInternal;
		TCFuture<int> f_Run()
		{
			auto Key = fg_RandomID(mp_pInternal->m_Owned);
			mp_pInternal->m_Owned[Key];
			co_await fg_Work();
			// Design 1: the pimpl's unique owner read on the own object is the same object across a suspension: silent (these shapes).
			mp_pInternal->m_Owned.f_Remove(Key); // design 1 a
			co_return 0;
		}
		TCFuture<int> f_RunLocal()
		{
			auto &Internal = *mp_pInternal;
			auto Key = fg_RandomID(Internal.m_Owned);
			Internal.m_Owned[Key];
			co_await fg_Work();
			Internal.m_Owned.f_Remove(Key); // design 1 b
			co_return 0;
		}
	};
}

namespace NOwnerGap
{
	struct CApp : CPhaseActor
	{
		DMibActorEntries(Destroy, Owner) CMap mp_Owned;
		void f_Twice()
		{
			auto Key = fg_RandomID(mp_Owned);
			mp_Owned[Key];
			mp_Owned.f_Remove(Key);
			// FIXME(owner-gap): decided: a removal by a key after a removal by the same key: reported.
			mp_Owned.f_Remove(Key); // Owner gap
		}
	};
}

namespace NR3
{
	struct CState { DMibActorEntries(Destroy) CMap m_Items; };
	struct CBox
	{
		alignas(CState) unsigned char m_Storage[sizeof(CState)];
		CState &f_Get() { return *reinterpret_cast<CState *>(m_Storage); }
	};
	template <typename t_CType> void fg_TakeAny(t_CType &_Value);
	struct CApp : CPhaseActor
	{
		CBox mp_Box;
		void f_Raw()
		{
			// FIXME(R3): decided: a holder in raw storage given to generic code is judged at the call: reported outside the phases.
			fg_TakeAny(mp_Box); // R3
		}
	};
}
