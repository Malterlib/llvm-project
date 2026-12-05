// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=NEW %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OLD %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: old}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=INPLACE %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-coroutine-lambda-call.Engine: new}}" -- -I %S/Inputs

// Assignment 40, item 1 (CONTRACTS.md §2.3 "Usability on real actors", P3; SOLVER.md §9c): the credit of
// DMibRunsGivenFunctionInPlace in the entries rule. A closure written at an argument bound to a parameter declared so is
// judged as a lambda called in place there, zero or more times: its by-reference capture of a local is proven by ALL the
// local's stores, those of the function that made the closure (recorded there when that capture is the only thing that
// takes the local's address and the closure is given only to that parameter) and those of the closure's own body. The
// new engine only (the old engine has no such credit: it reports every line of the closures below). Marks: C-new clean
// in the new engine, W reported by both.
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
// A model collection's lookup or insertion: a part of the collection, read by its const view.
template <typename t_CResult, typename t_CObject> t_CResult fg_ModelResult(DMibReturnsPart() t_CObject const &_Object);
namespace NInPlaceCredit
{
	struct CE { int m_V = 0; };
	template <typename t_CValue>
	struct TCList
	{
		using value_type = t_CValue;
		t_CValue *f_Find(int _Key) { return fg_ModelResult<t_CValue *>(*this); }
		CE *mp_pFirst = nullptr;
	};
	template <typename tf_CFunction>
	bool fg_Visit(int _X, DMibRunsGivenFunctionInPlace tf_CFunction &&_fOnValid)
	{
		if (_X)
			_fOnValid(_X);
		return _X != 0;
	}
	template <typename tf_CFunction>
	bool fg_VisitByValue(int _X, DMibRunsGivenFunctionInPlace tf_CFunction _fOnValid)
	{
		if (_X)
			_fOnValid(_X);
		return _X != 0;
	}
	template <typename tf_CFunction>
	bool fg_VisitUndeclared(int _X, tf_CFunction &&_fOnValid)
	{
		if (_X)
			_fOnValid(_X);
		return _X != 0;
	}
	template <typename tf_CFunction>
	bool fg_Wrap(int _X, tf_CFunction &&_fOnValid)
	{
		return fg_Visit(_X, static_cast<tf_CFunction &&>(_fOnValid));
	}
	void *g_pKept = nullptr;
	template <typename tf_CFunction>
	tf_CFunction &&fg_Keep(tf_CFunction &&_fOnValid)
	{
		g_pKept = &_fOnValid;
		return static_cast<tf_CFunction &&>(_fOnValid);
	}
	// Declared so, but its body keeps the callable: reported in that body (malterlib-coroutine-lambda-call); the credit
	// is still given by the declaration.
	template <typename tf_CFunction>
	bool fg_VisitKeeps(int _X, DMibRunsGivenFunctionInPlace tf_CFunction &&_fOnValid)
	{
		g_pKept = &_fOnValid; // W (malterlib-coroutine-lambda-call)
// CHECK-MESSAGES-INPLACE: :[[@LINE-1]]:13: warning: 'fg_VisitKeeps' is declared to call the callable it is given only before it returns (DMibR{{.*}}
		_fOnValid(_X);
		return true;
	}
	struct CBase
	{
		template <typename tf_CFunction>
		void f_Visit(DMibRunsGivenFunctionInPlace tf_CFunction &&_fOnValid) { _fOnValid(1); }
	};
	// A closure written at such a call while the object is made: what its body reads of the object is judged by the
	// hand-out rule where the closure is made (the record of its questions assumes every such capture credited).
	struct CMade : NMib::NConcurrency::CPhaseActor
	{
		DMibActorEntries(Destroy) TCList<CE> mp_List;
		int m_i;
		DMibActorEntriesOf(mp_List) CE *mp_pLate = nullptr;
		DMibActorEntriesOf(mp_List) CE *mp_pCurrent = nullptr;
		CMade()
			: m_i(({ CE *pEntry = nullptr; fg_Visit(1, [&](int) { pEntry = mp_pLate; mp_pCurrent = pEntry; }); 0; })) // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:48: warning: 'mp_pLate' is declared to point to an entry of 'mp_List' (DMibActorEntriesOf), but is read{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:91: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' (DMibActorEntriesOf), but what{{.*}}
		{
		}
	};
	struct CApp : NMib::NConcurrency::CPhaseActor
	{
		DMibActorEntries(Destroy) TCList<CE> mp_List;
		DMibActorEntriesOf(mp_List) CE *mp_pCurrent = nullptr;
		CE m_Foreign;
		void fp_Report(DMibActorEntriesOf(mp_List) CE &_Entry);
		void f_C1(int _Key)
		{
			if (auto *pEntry = mp_List.f_Find(_Key))
				fg_Visit(_Key, [&](int) { fp_Report(*pEntry); }); // C-new
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:41: warning: '_Entry' is declared to point to an entry of 'mp_List' (DMibActorEntriesOf), but what is g{{.*}}
		}
		void f_C2(int _Key)
		{
			CE *pEntry = mp_List.f_Find(_Key);
			fg_Visit(_Key, [&](int _X) { pEntry = mp_List.f_Find(_X); if (pEntry) fp_Report(*pEntry); }); // C-new: re-pointed in the closure to another entry
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:84: warning: '_Entry' is declared to point to an entry of 'mp_List' (DMibActorEntriesOf), but what is g{{.*}}
		}
		void f_C3(int _Key)
		{
			CE *pEntry = nullptr;
			fg_VisitByValue(_Key, [&](int) { if (pEntry) mp_pCurrent = pEntry; }); // C-new: by value, null
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:63: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' (DMibActorEntriesOf), but what{{.*}}
		}
		void f_C4(int _Key)
		{
			auto *pEntry = mp_List.f_Find(_Key);
			fg_Visit(_Key, [&](int) { fg_Visit(1, [&](int) { mp_pCurrent = pEntry; }); }); // W (a stated limit: a capture of a capture isn't credited)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:67: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' (DMibActorEntriesOf), but what{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:67: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' (DMibActorEntriesOf), but what{{.*}}
		}
		void f_C5(int _Key)
		{
			auto *pEntry = mp_List.f_Find(_Key);
			fg_VisitKeeps(_Key, [&](int) { if (pEntry) fp_Report(*pEntry); }); // C-new: by the callee's declaration
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:57: warning: '_Entry' is declared to point to an entry of 'mp_List' (DMibActorEntriesOf), but what is g{{.*}}
		}
		void f_C6(int _Key, CBase &_Base)
		{
			auto *pEntry = mp_List.f_Find(_Key);
			_Base.f_Visit([&](auto) { if (pEntry) mp_pCurrent = pEntry; }); // C-new: a member function, a generic lambda
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:56: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' (DMibActorEntriesOf), but what{{.*}}
		}
		template <typename t_CKey>
		void f_C7(t_CKey _Key)
		{
			CE *pEntry = nullptr;
			fg_Visit(1, [&](int) { pEntry = mp_List.f_Find(_Key); if (pEntry) fp_Report(*pEntry); }); // C-new: null where made, an entry in the closure; a template
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:80: warning: '_Entry' is declared to point to an entry of 'mp_List' (DMibActorEntriesOf), but what is g{{.*}}
		}
		void f_C7Use() { f_C7(1); }
		void f_C8(int _Key)
		{
			CE *const pEntry = mp_List.f_Find(_Key);
			fg_Visit(_Key, [&](int) { if (pEntry) fp_Report(*pEntry); }); // C-new: a const local (no capture can change it)
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:52: warning: '_Entry' is declared to point to an entry of 'mp_List' (DMibActorEntriesOf), but what is g{{.*}}
		}
		void f_L1(int _Key)
		{
			auto *pEntry = mp_List.f_Find(_Key);
			fg_Visit(_Key, [&](int) { if (pEntry) mp_pCurrent = pEntry; }); // W (a stated limit: two closures capture it, so it is taken twice)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:56: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' (DMibActorEntriesOf), but what{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:56: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' (DMibActorEntriesOf), but what{{.*}}
			fg_Visit(_Key, [&](int) { if (pEntry) mp_pCurrent = pEntry; }); // W (the same)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:56: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' (DMibActorEntriesOf), but what{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:56: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' (DMibActorEntriesOf), but what{{.*}}
		}
		void f_L2(int _Key)
		{
			auto *pEntry = mp_List.f_Find(_Key);
			fg_Visit(_Key, [&](int) {});
			if (pEntry)
				mp_pCurrent = pEntry; // C (not captured: the local is the maker's own)
		}
		// Wrong neighbours: still reported.
		void f_W1(int _Key)
		{
			if (auto *pEntry = mp_List.f_Find(_Key))
				fg_VisitUndeclared(_Key, [&](int) { fp_Report(*pEntry); }); // W: the callee not declared
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:51: warning: '_Entry' is declared to point to an entry of 'mp_List' (DMibActorEntriesOf), but what is g{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:51: warning: '_Entry' is declared to point to an entry of 'mp_List' (DMibActorEntriesOf), but what is g{{.*}}
		}
		void f_W2(int _Key)
		{
			if (auto *pEntry = mp_List.f_Find(_Key))
			{
				auto fVisit = [&](int) { fp_Report(*pEntry); }; // W: the closure held in a local and passed
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:40: warning: '_Entry' is declared to point to an entry of 'mp_List' (DMibActorEntriesOf), but what is g{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:40: warning: '_Entry' is declared to point to an entry of 'mp_List' (DMibActorEntriesOf), but what is g{{.*}}
				fg_Visit(_Key, fVisit);
			}
		}
		void f_W3(int _Key)
		{
			if (auto *pEntry = mp_List.f_Find(_Key))
				fg_Wrap(_Key, [&](int) { fp_Report(*pEntry); }); // W: a wrapper not declared
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:40: warning: '_Entry' is declared to point to an entry of 'mp_List' (DMibActorEntriesOf), but what is g{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:40: warning: '_Entry' is declared to point to an entry of 'mp_List' (DMibActorEntriesOf), but what is g{{.*}}
		}
		void f_W4(int _Key)
		{
			CE *pEntry = mp_List.f_Find(_Key);
			fg_Visit(_Key, [&](int) { mp_pCurrent = pEntry; }); // W: re-pointed after the call (all stores: the letter)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:44: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' (DMibActorEntriesOf), but what{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:44: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' (DMibActorEntriesOf), but what{{.*}}
			pEntry = &m_Foreign;
		}
		void f_W5(int _Key)
		{
			CE *pEntry = mp_List.f_Find(_Key);
			pEntry = &m_Foreign;
			fg_Visit(_Key, [&](int) { mp_pCurrent = pEntry; }); // W: re-pointed before the call
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:44: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' (DMibActorEntriesOf), but what{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:44: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' (DMibActorEntriesOf), but what{{.*}}
		}
		void f_W6(int _Key)
		{
			if (auto *pEntry = mp_List.f_Find(_Key))
				fg_Visit(_Key, fg_Keep([&](int) { fp_Report(*pEntry); })); // W: the closure also stored
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:49: warning: '_Entry' is declared to point to an entry of 'mp_List' (DMibActorEntriesOf), but what is g{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:49: warning: '_Entry' is declared to point to an entry of 'mp_List' (DMibActorEntriesOf), but what is g{{.*}}
		}
		void f_W7(int _Key)
		{
			CE *pEntry = mp_List.f_Find(_Key);
			fg_Visit(_Key, [&](int) { pEntry = &m_Foreign; }); // W (at the use below): re-pointed by the closure
			fg_Visit(_Key, [&](int) { mp_pCurrent = pEntry; });
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:44: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' (DMibActorEntriesOf), but what{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:44: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' (DMibActorEntriesOf), but what{{.*}}
		}
		void f_W8(int _Key)
		{
			CE *pEntry = mp_List.f_Find(_Key);
			fg_Visit(_Key, [&](int) { pEntry = &m_Foreign; mp_pCurrent = pEntry; }); // W: re-pointed in the closure
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:65: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' (DMibActorEntriesOf), but what{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:65: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' (DMibActorEntriesOf), but what{{.*}}
		}
		void f_W9(int _Key, CApp &_Other)
		{
			CE *pEntry = _Other.mp_List.f_Find(_Key);
			fg_Visit(_Key, [&](int) { mp_pCurrent = pEntry; }); // W: another object's entry
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:44: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' (DMibActorEntriesOf), but what{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:44: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' (DMibActorEntriesOf), but what{{.*}}
		}
		void f_W10(int _Key)
		{
			CE *pEntry = mp_List.f_Find(_Key);
			CE **ppEntry = &pEntry;
			fg_Visit(_Key, [&](int) { mp_pCurrent = pEntry; }); // W: its address taken elsewhere
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:44: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' (DMibActorEntriesOf), but what{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:44: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' (DMibActorEntriesOf), but what{{.*}}
			*ppEntry = &m_Foreign;
		}
		void f_W12(int _Key)
		{
			CE *pEntry = mp_List.f_Find(_Key);
			fg_Visit(_Key, [&](int) { mp_pCurrent = pEntry; }); // C-new: re-pointed after the call to another entry
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:44: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' (DMibActorEntriesOf), but what{{.*}}
			pEntry = mp_List.f_Find(_Key + 1);
			mp_pCurrent = pEntry; // W (a stated limit: a local such a closure captures stays taken for the maker's own reads)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:18: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' (DMibActorEntriesOf), but what{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:18: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' (DMibActorEntriesOf), but what{{.*}}
		}
		void f_W13(int _Key, CBase &_Base)
		{
			auto *pEntry = mp_List.f_Find(_Key);
			auto fVisit = [&](auto) { if (pEntry) mp_pCurrent = pEntry; }; // W: held in a local and moved to the call
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:56: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' (DMibActorEntriesOf), but what{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:56: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' (DMibActorEntriesOf), but what{{.*}}
			_Base.f_Visit(static_cast<decltype(fVisit) &&>(fVisit));
		}
		// A local whose one store is itself loaded (`p = p;`) has no origin (the search for one ended only in a crash
		// of the engine before Assignment 40); a by-copy capture of a local given it.
		template <typename tf_CFunction> static void fs_Later(tf_CFunction _f);
		void f_W14(CE *_pF)
		{
			_pF = _pF;
			CE *pLater = _pF;
			fs_Later([=, this] { mp_pCurrent = pLater; }); // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:39: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' (DMibActorEntriesOf), but what{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:39: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' (DMibActorEntriesOf), but what{{.*}}
			CE *pInPlace = _pF;
			fg_Visit(1, [&](int) { mp_pCurrent = pInPlace; }); // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:41: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' (DMibActorEntriesOf), but what{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:41: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' (DMibActorEntriesOf), but what{{.*}}
		}
		void f_W11(int _Key)
		{
			CE *pEntry = mp_List.f_Find(_Key);
			fg_Visit(_Key, [&](int) { CE **pp = &pEntry; *pp = &m_Foreign; mp_pCurrent = pEntry; }); // W: its address taken in the closure
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:81: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' (DMibActorEntriesOf), but what{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:81: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' (DMibActorEntriesOf), but what{{.*}}
		}
	};
}
