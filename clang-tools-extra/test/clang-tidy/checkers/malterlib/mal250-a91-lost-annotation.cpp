// RUN: %check_clang_tidy -check-suffixes=PHASE -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffixes=CALL -std=c++23-or-later %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffixes=TL -std=c++23-or-later %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Assignment 91 item 2: a lost annotation is an error. A non-const reference or pointer to an annotated variable,
// member or parameter (through which what the annotation promises could be broken), or a pointer to a function
// declared to return thread-local data (through which its calls no longer say so), bound where the receiving
// declaration doesn't carry the annotation, given to a parameter, stored, returned or captured by a closure that
// leaves, is reported where it is bound. The VALUE of what is guaranteed, passed on, loses nothing. The explicit
// opt-out: a call of a function declared DMibDropsAnnotation (fg_Unannotated): the binding through it is not reported.
// Lines marked W must warn, C must stay clean.

#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"

namespace NA91L
{
	struct CPlain { int m_X = 0; CPlain *m_pNext = nullptr; };
	inline CPlain g_Plain;
	struct CE { int m_V = 0; };
	using CMap = NMib::NContainer::TCMap<int, CE>;
	void fg_TakePtrRef(CPlain const *&_p);
	void fg_TakeEntryRef(CE *&_p);
	void fg_TakeInt(int &_i);
	void fg_TakePointer(CPlain const *_p);
	template <typename F> void fg_Keep(F &&_f);
	inline CPlain const **g_ppPlain = nullptr;
	inline CE **g_ppEntry = nullptr;
	inline int *g_pInt = nullptr;
	struct CApp : NMib::NConcurrency::CPhaseActor
	{
		DMibStaticStorage CPlain const *m_pS = nullptr;
		DMibActorEntries(Destroy) CMap mp_Map;
		DMibActorEntriesOf(mp_Map) CE *mp_pCur = nullptr;
		DMibActorEntryCleared(mp_Map) CE *mp_pCleared = nullptr;
		DMibSetInConstructor int m_Fixed = 0;

		// DMibStaticStorage: the slot's view, at each boundary.
		void s1() { fg_TakePtrRef(m_pS); } // W given to a parameter
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:29: warning: 'm_pS' is declared to point to what has static storage durat{{.*}}
		void s1o() { fg_TakePtrRef(fg_Unannotated(m_pS)); } // C the opt-out
		void s2() { g_ppPlain = &m_pS; } // W stored
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:27: warning: 'm_pS' is declared to point to what has static storage durat{{.*}}
		void s2o() { g_ppPlain = &fg_Unannotated(m_pS); } // C
		CPlain const *&s3() { return m_pS; } // W returned
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:32: warning: 'm_pS' is declared to point to what has static storage durat{{.*}}
		CPlain const *&s3o() { return fg_Unannotated(m_pS); } // C
		void s4() { DMibStaticStorage CPlain const *pL = &g_Plain; fg_Keep([&pL]() { (void)pL; }); } // W captured by a closure that leaves
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:72: warning: 'pL' is declared to point to what has static storage duratio{{.*}}
		void s4o() { DMibStaticStorage CPlain const *pL = &g_Plain; fg_Keep([&p = fg_Unannotated(pL)]() { (void)p; }); } // C
		void s5() { fg_TakePointer(m_pS); } // C the value passed on
		void s6() { fg_Keep([this]() { m_pS = nullptr; }); } // C the object: its type carries the annotation

		// DMibActorEntriesOf.
		void e1() { fg_TakeEntryRef(mp_pCur); } // W
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:31: warning: 'mp_pCur' is declared to point to an entry of 'mp_Map' (DMib{{.*}}
		void e1o() { fg_TakeEntryRef(fg_Unannotated(mp_pCur)); } // C
		void e2() { g_ppEntry = &mp_pCur; } // W
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:27: warning: 'mp_pCur' is declared to point to an entry of 'mp_Map' (DMib{{.*}}
		void e2o() { g_ppEntry = &fg_Unannotated(mp_pCur); } // C
		CE *&e3() { return mp_pCur; } // W
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:22: warning: 'mp_pCur' is declared to point to an entry of 'mp_Map' (DMib{{.*}}
		CE *&e3o() { return fg_Unannotated(mp_pCur); } // C

		// DMibActorEntryCleared (verified as DMibActorEntriesOf for its views).
		void c1() { fg_TakeEntryRef(mp_pCleared); } // W
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:31: warning: 'mp_pCleared' is declared to point to an entry of 'mp_Map' a{{.*}}
		void c1o() { fg_TakeEntryRef(fg_Unannotated(mp_pCleared)); } // C
		void c2() { g_ppEntry = &mp_pCleared; } // W
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:27: warning: 'mp_pCleared' is declared to point to an entry of 'mp_Map' a{{.*}}
		CE *&c3() { return mp_pCleared; } // W
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:22: warning: 'mp_pCleared' is declared to point to an entry of 'mp_Map' a{{.*}}

		// DMibSetInConstructor.
		void f1() { fg_TakeInt(m_Fixed); } // W
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:15: warning: 'm_Fixed' is declared to change only while its object is mad{{.*}}
		void f1o() { fg_TakeInt(fg_Unannotated(m_Fixed)); } // C
		void f2() { g_pInt = &m_Fixed; } // W
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:15: warning: 'm_Fixed' is declared to change only while its object is mad{{.*}}
		void f2o() { g_pInt = &fg_Unannotated(m_Fixed); } // C
		int &f3() { return m_Fixed; } // W
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:15: warning: 'm_Fixed' is declared to change only while its object is mad{{.*}}
		int &f3o() { return fg_Unannotated(m_Fixed); } // C
		void f4() { fg_Keep([&]() { m_Fixed = 1; }); } // W
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:31: warning: 'm_Fixed' is declared to change only while its object is mad{{.*}}
		void f5() { fg_Unannotated(m_Fixed) = 2; } // C
	};

	// DMibKeepsGivenFunction and DMibRunsGivenFunctionInPlace: the callable given on.
	template <typename F> void fg_TakeRef(F &_f) { (void)_f; }
	template <typename F> void fg_Keeper(DMibKeepsGivenFunction F _f) { fg_TakeRef(_f); } // W
// CHECK-MESSAGES-CALL: :[[@LINE-1]]:81: warning: 'fg_Keeper' is declared to keep the callable it is given (DM{{.*}}
	template <typename F> void fg_KeeperO(DMibKeepsGivenFunction F _f) { fg_TakeRef(fg_Unannotated(_f)); } // C
	template <typename F> void fg_InPlace(DMibRunsGivenFunctionInPlace F &&_f) { fg_TakeRef(_f); } // W
// CHECK-MESSAGES-CALL: :[[@LINE-1]]:90: warning: 'fg_InPlace' is declared to call the callable it is given on{{.*}}
	template <typename F> void fg_InPlaceO(DMibRunsGivenFunctionInPlace F &&_f) { fg_TakeRef(fg_Unannotated(_f)); } // C
	inline void fg_Use() { fg_Keeper([] {}); fg_KeeperO([] {}); fg_InPlace([] {}); fg_InPlaceO([] {}); }

	// DMibReturnsThreadLocal: a pointer to the function.
	DMibReturnsThreadLocal CPlain &fg_Hidden();
	using FHidden = CPlain &();
	inline FHidden *g_pHidden = nullptr;
	void fg_TakeFunction(FHidden *_pFunction);
	struct CKeeps { FHidden *m_pFunction = nullptr; };
	inline FHidden *g_pHiddenInitialized = &fg_Hidden; // W in a global's initializer
// CHECK-MESSAGES-TL: :[[@LINE-1]]:42: warning: 'fg_Hidden' is declared to return thread-local data of the t{{.*}}
	inline FHidden *g_pHiddenDropped = &fg_Unannotated(fg_Hidden); // C
	inline void t1() { g_pHidden = &fg_Hidden; } // W stored
// CHECK-MESSAGES-TL: :[[@LINE-1]]:34: warning: 'fg_Hidden' is declared to return thread-local data of the t{{.*}}
	inline void t2() { fg_TakeFunction(&fg_Hidden); } // W given to a parameter
// CHECK-MESSAGES-TL: :[[@LINE-1]]:38: warning: 'fg_Hidden' is declared to return thread-local data of the t{{.*}}
	inline FHidden *t3() { return &fg_Hidden; } // W returned
// CHECK-MESSAGES-TL: :[[@LINE-1]]:33: warning: 'fg_Hidden' is declared to return thread-local data of the t{{.*}}
	inline void t4(CKeeps &_Keeps) { FHidden *pLocal = &fg_Hidden; _Keeps.m_pFunction = pLocal; } // W stored, through a local
// CHECK-MESSAGES-TL: :[[@LINE-1]]:86: warning: 'fg_Hidden' is declared to return thread-local data of the t{{.*}}
	inline void t5() { FHidden *pLocal = &fg_Hidden; fg_Keep([pLocal]() { (void)pLocal(); }); } // W captured by a closure that leaves
// CHECK-MESSAGES-TL: :[[@LINE-1]]:60: warning: 'fg_Hidden' is declared to return thread-local data of the t{{.*}}
	inline int t6() { FHidden *pLocal = &fg_Hidden; return pLocal().m_X; } // C a local, called
	inline void t7() { fg_TakeFunction(&fg_Unannotated(fg_Hidden)); } // C the opt-out
	DMibReturnsThreadLocal inline CPlain &t8() { FHidden *pLocal = &fg_Hidden; return pLocal(); } // C
	// A direct call forms no pointer: the function is no root of the thread-local rule (refused, it isn't warned by it;
	// the value rules of the PHASE run warn it).
	inline int t9(int _i) { void *pLabel = &&Done; goto *pLabel; Done: return fg_Hidden().m_X + _i; } // C
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:41: warning: 't9' is not analysed by the malterlib checks because it uses{{.*}}
}

// The same annotation on a reference parameter to a pointer means "refers to a pointer declared so" (the coordinator's
// form, Assignment 91 item 2): bound only to such a pointer, judged in the callee as its own annotated variable.
namespace NA91S
{
	struct CPlain { int m_X = 0; };
	inline CPlain g_Plain;
	void fg_Callee(DMibStaticStorage CPlain const *&_rp, CPlain const *_pOther)
	{
		_rp = &g_Plain; // C
		_rp = _pOther; // W stored through it: not static
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:9: warning: '_rp' is declared to refer to a pointer that points to what {{.*}}
		DMibStaticStorage CPlain const *pS = _rp; (void)pS; // C what it holds is static
	}
	void fg_Plain(CPlain const *&_rp);
	inline void fg_PassOn(DMibStaticStorage CPlain const *&_rp) { fg_Callee(_rp, nullptr); } // C given on to one declared so
	inline void fg_PassPlain(DMibStaticStorage CPlain const *&_rp) { fg_Plain(_rp); } // W lost
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:76: warning: '_rp' is declared to refer to a pointer that points to what {{.*}}
	DMibStaticStorage inline CPlain const *g_pS = nullptr;
	struct CHolder
	{
		DMibStaticStorage CPlain const *m_pS = nullptr;
		void f_Call() { fg_Callee(m_pS, nullptr); } // C
	};
	inline void fg_Caller()
	{
		fg_Callee(g_pS, nullptr); // C
		CPlain const *pPlain = nullptr;
		fg_Callee(pPlain, nullptr); // W a pointer not declared so
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:13: warning: '_rp' is declared to refer to a pointer that points to what {{.*}}
	}
}
