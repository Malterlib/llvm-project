// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs -fblocks

// The decided verdicts NY1 to NY21 for malterlib-actor-phase's collections, each pinned at what the check does. An
// item the check does has its ordinary pins. An item still open says so in a FIXME with the decided verdict: building
// it changes a pin here, which then must be updated. The Owner rule's stated limit L13 is tested by
// mal250-a81-owner-gap.cpp.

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
			// NY1: code that isn't known given the collection in a constructor: given away.
			g_pTaker->f_Take(mp_Items); // NY1
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'f_Take', whose parameter '_Items', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		}
		DMibActorPhase(Destroy) TCFuture<int> fp_Destroy() override
		{
			// NY2: the same in a function of the phases: given away.
			g_pTaker->f_Take(mp_Items); // NY2
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'f_Take', whose parameter '_Items', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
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
			// NY3: a pointer given by T *&&, T *const & or to fg_Keep(T &&) in a constructor: given away (the pointer's temporary is kept by the callee).
			fg_FillPtrRef(&mp_Items); // NY3 a
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'fg_FillPtrRef', whose parameter '_pItems', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
			fg_FillPtrConstRef(&mp_Items); // NY3 b
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'fg_FillPtrConstRef', whose parameter '_pItems', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
			fg_Keep(&mp_Items); // NY3 c
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'fg_Keep', whose parameter '_Value', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
			// NY4: an iterator given by value in a constructor: given away .
			fg_KeepIterator(mp_Items.f_GetIterator()); // NY4
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is copied here, an iterator or view of it, into '_It', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		}
	};
}

namespace NNY5
{
	struct CApp : CPhaseActor // W [switch R3 section 2]
	{
		DMibActorEntries(Destroy) CMap mp_Subscriptions;
		CMap::CIterator mp_iKept;
		DMibActorPhase(Destroy) TCFuture<int> fp_Destroy() override
		{
			mp_iKept = mp_Subscriptions.f_GetIterator();
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'mp_Subscriptions' is declared to lose entries only in Destroy, but it is stored here into 'mp_iKept', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
			co_return 0;
		}
		void f_RemoveKept()
		{
			// FIXME(NY5): decided: a removal through a kept iterator whose collection can't be told, outside the member's phases: reported (C2, to be measured on the real tree first). Not built: the root isn't scoped (no followed member named), and the rows have no rule naming a collection for a handle whose collection can't be told: the measurement needs that rule first.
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
			auto const ID = fg_RandomID(mp_Uploads); // W [switch R3 section 5 / D3]
			mp_Uploads[ID];
			int *p = nullptr;
			auto OnResume = co_await fg_OnResume([&]() -> CExceptionPointer { p = mp_Uploads.f_FindEqual(ID); return {}; });
			co_await fg_Work();
			// NY6: a fresh key read by a by-reference capture keeps the Owner credit: silent.
			mp_Uploads.f_Remove(ID); // NY6
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_Uploads' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(mp_Uploads); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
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
	TCFuture<int> CServerApp::CServer::f_Run() // W [switch R3 section 5 / D3]
	{
		auto ID = fg_RandomID(m_pThis->mp_Jobs);
		m_pThis->mp_Jobs[ID];
		co_await fg_Work();
		// NY7: the own object's pointer keeps its identity across a suspension: silent.
		m_pThis->mp_Jobs.f_Remove(ID); // NY7 a
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Jobs' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(mp_Jobs); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
		co_return 0;
	} // W [switch R3 section 5 / D3]
	TCFuture<int> CServerApp::CInternal::f_Run()
	{
		auto ID = fg_RandomID(m_pThis->mp_Jobs);
		m_pThis->mp_Jobs[ID];
		co_await fg_Work();
		m_pThis->mp_Jobs.f_Remove(ID); // NY7 b
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Jobs' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(mp_Jobs); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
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
		// NY8: two reports on one line, the removal and the keeping in a local closure called in place.
		void f_Line() { mp_Items.f_Clear(); auto fKeep = [this] { mp_pCurrent = &mp_State; }; fKeep(); } // NY8
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	};
}

namespace NNY9
{
	struct CE { int m_V; };
	// NY9: the pointer in an anonymous union names the member of the class around it and is
	// credited; that class's implicit copy is the class rule's (R6.4: reported at the class); the anonymous union's own
	// implicit operations are no code of their own.
	struct CI
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'CI' declares 'm_pEntry', a member declared to hold entries of 'm_Ma{{.*}}
	{
		TCMap<int, CE> m_Map;
		union
		{
			DMibActorEntryCleared(m_Map) CE *m_pEntry;
			long m_Bits;
		};
	};
	void fg_Union(CI &I)
	{
		I.m_pEntry = nullptr;
		I.m_Bits = 8;
		// NY9: the clearing past the anonymous member is the pointer's; the store into another member of its union disturbs: reported.
		I.m_Map.f_Remove(1); // NY9
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_Map' loses an entry here, but 'm_pEntry', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	} // W [switch R3 section 6 / D7]
}

namespace NNY10
{
	struct CH { DMibActorEntries(Destroy) CMap m_M; };
	template <class t_CType> void fg_ResetT(t_CType &_V) { _V = {}; }
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'm_M' is declared to lose entries only in Destroy, but what holds it is assigned here without the authority of those phases on its own object (names rule N2)
	void (*g_pfTake)(CH &) = &fg_ResetT<CH>;
	struct CVirtualTaker { virtual void f_Take(CH &_H); };
	CVirtualTaker *g_pVirtualTaker;
	struct CApp : CPhaseActor
	{ // C [switch R2: reported where the rule puts it]
		CH mp_H;
		CApp *mp_pOther = nullptr; // C [switch R1: a holder handed on keeps its annotation]
		void f_Loaded()
		{
			// NY10: a holder reached through a loaded pointer, given to generic or unknown code: given away at the call (and not judged in fg_ResetT's body: NY12).
			g_pfTake(mp_pOther->mp_H); // NY10 a
			g_pVirtualTaker->f_Take(mp_pOther->mp_H); // NY10 b
		}
	}; // W [switch R3 section 6 / D7]
}

namespace NNY11
{
	struct CH { DMibActorEntries(Destroy) CMap m_M; };
	template <typename t_CType> void g_Reset(t_CType &_V) { _V = {}; } // NY12 body [switch: C, R2: reported where the rule puts it]
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'm_M' is declared to lose entries only in Destroy, but what holds it is assigned here without the authority of those phases on its own object (names rule N2)
	struct CApp : CPhaseActor
	{
		CH mp_H;
		DMibActorPhase(Destroy) TCFuture<int> fp_Destroy() override
		{
			auto fReset = [](auto &_V) { _V = {}; }; // NY11 body
			// FIXME(NY11): decided: a local generic lambda on the own holder in a function of the phases is allowed; its body isn't judged. Not built: the closure's root judges `_V = {}` on its parameter's referent as code of fp_Destroy on another object; the generic-code test (genericRoot) isn't what decides it there.
			fReset(mp_H); // NY11
			// NY12: generic code's body isn't judged for a holder that entered it generically.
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
			// NY15: a fresh key copied into a followed local struct member is an unchanged copy: silent.
			mp_Transfers.f_Remove(State.m_ID); // NY15
		}
		void f_NeverAdded()
		{
			auto ID = fg_RandomID(mp_Owned);
			// NY16: a fresh key never added: reported, also by the rows.
			mp_Owned.f_Remove(ID); // NY16
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_Owned' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(mp_Owned); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
		}
	};
}

namespace NNY17
{
	void fg_Process(CMap::CIterator _It);
	struct CApp : CPhaseActor
	{
		DMibActorEntries(Destroy) CMap mp_Requests;
		void f_Give()
		{
			// NY17: a non-const iterator given to a function without a body: a change where given.
			fg_Process(mp_Requests.f_GetIterator()); // NY17
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'mp_Requests' is declared to lose entries only in Destroy, but it is copied here, an iterator or view of it, into '_It', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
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
			// NY18: a view stored into an object too large for the solver's cells: "not analysed", said at the function (F5).
			Large.m_pLast = &mp_Items; // NY18
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is stored here into 'm_pLast', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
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
			// NY21: a member function of the collection called through a pointer that can be more than one function: given away, also in a function of the phases.
			(void)(mp_Items.*pfMake)(); // NY21
// CHECK-MESSAGES: :[[@LINE-1]]:11: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is given here to code that can't be named (names rule N1d)
			co_return 0;
		}
	};
}

namespace NNY18b
{
#define DA79Q4(n) int m_i##n##0, m_i##n##1, m_i##n##2, m_i##n##3;
#define DA79Q16(n) DA79Q4(n##0) DA79Q4(n##1) DA79Q4(n##2) DA79Q4(n##3)
#define DA79Q64(n) DA79Q16(n##0) DA79Q16(n##1) DA79Q16(n##2) DA79Q16(n##3)
	struct CApp;
	// NY18, the sixth review's B1: an object too large for the cells into which its constructor stores a view.
	struct CBig
	{
		CMap const *m_p;
		DA79Q64(a) DA79Q64(b) DA79Q64(c) DA79Q64(d)
		CBig(CApp const &_App);
	};
	struct CApp : CPhaseActor
	{
		DMibActorEntries(Destroy) CMap mp_Items;
		void f_B1() { CBig Big(*this); const_cast<CMap *>(Big.m_p)->f_Clear(); } // NY18 b: reported, "not analysed"
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: the const of a collection is cast away here, through a view the names rule can't follow to its name (names rule N1f)
	};
	CBig::CBig(CApp const &_App) : m_p(&_App.mp_Items) {}
}

// The decisions of the log after the rewrite.
namespace NU1
{
	struct CApp : CPhaseActor
	{
		DMibActorEntries(Destroy) CMap mp_Items;
		CApp()
		{
			// U1: the address converted in a constructor: given away; in a function of the phases: allowed. [switch: W, R3 section 10]
			(void)reinterpret_cast<unsigned long>(&mp_Items); // U1 constructor
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is converted here to an integer (names rule N1f)
		}
		DMibActorPhase(Destroy) TCFuture<int> fp_Destroy() override
		{
			(void)reinterpret_cast<unsigned long>(&mp_Items); // U1 phase
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is converted here to an integer (names rule N1f)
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
			// U4: what a function without a body gives back may be the view it was given: given away to unknown code.
			g_pTaker->f_Take(fg_IdBodiless(mp_Items)); // U4
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'fg_IdBodiless', whose parameter '_Items', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
			co_return 0;
		}
	};
}

namespace NF1
{
	struct CApp : CPhaseActor
	{ // C [R40, 2.1.5]
		DMibActorEntries(Destroy) CMap mp_Items;
		void f_Store()
		{
			CMap *pItems = nullptr;
			// F1: a closure's store into a local it captured by reference is the maker's own store: followed, then only read: silent.
			auto fSet = [&] { pItems = &mp_Items; }; // F1
			fSet();
			(void)pItems->f_FindEqual("a");
		}
	};
}

namespace NCaptured
{
	struct CApp : CPhaseActor
	{
		DMibActorEntries(Destroy) CMap mp_Items; // W [switch R3 D3]
		TCFunction<void ()> mp_fLater;
		void f_CaptureIterator()
		{
			auto It = mp_Items.f_GetIterator();
			// Captured classes: a handle captured by copy is followed into the closure's body, which only reads: silent. [switch: W, R3 D3]
			mp_fLater = [It] { (void)*It; }; // captured class
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'mp_Items' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare the local DMibActorEntries, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		}
		void f_InitCaptureByReference()
		{
			// Init-captures: an init-capture by reference is followed into the closure's body, which only reads: silent.
			mp_fLater = [&rItems = mp_Items] { (void)rItems.f_FindEqual("a"); }; // init-capture by reference
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'mp_Items' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare the local DMibActorEntries, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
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
		TCFuture<int> f_Run() // W [switch R3 section 5 / D3]
		{
			auto Key = fg_RandomID(mp_pInternal->m_Owned);
			mp_pInternal->m_Owned[Key];
			co_await fg_Work();
			// Design 1: the pimpl's unique owner read on the own object is the same object across a suspension: silent (these shapes).
			mp_pInternal->m_Owned.f_Remove(Key); // design 1 a
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'm_Owned' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(m_Owned); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
			co_return 0;
		}
		TCFuture<int> f_RunLocal() // W [switch R3 section 5 / D3]
		{
			auto &Internal = *mp_pInternal;
			auto Key = fg_RandomID(Internal.m_Owned);
			Internal.m_Owned[Key];
			co_await fg_Work();
			Internal.m_Owned.f_Remove(Key); // design 1 b
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'm_Owned' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(m_Owned); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
			co_return 0;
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
			// FIXME(R3): decided: a holder in raw storage given to generic code is judged at the call: reported outside the phases. Not built: the scoping before the rows (rootMayChangeFixed) doesn't use layoutHolds' raw-storage fact.
			fg_TakeAny(mp_Box); // R3
		}
	};
}
