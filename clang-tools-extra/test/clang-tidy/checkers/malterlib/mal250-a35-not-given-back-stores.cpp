// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=NEW %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OLD %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: old}}" -- -I %S/Inputs

// Assignment 35 (the coordinator's design (c) for DMibNotGivenBack, CONTRACTS.md §2.3 "Usability on real actors"): a
// parameter declared so is also not STORED, nor anything derived from it, where it can be read after the call. In the
// function's own body (also a constructor's, and one returning nothing or a truth value), a write of something in G(p)
// into anything but a local or temporary whose address is never taken (memory: a member, a global, the heap, a thrown
// object, the argument itself, a local whose address is taken, what a callee can write through a view it is given, a
// closure holding it) is reported where it is made. A callee's parameter declared so is given the argument without a
// write (its own body is verified the same way); a callee given only a view to const writes nothing (the call model;
// stated: one that keeps it in its own state isn't seen). The f_L cases are correct code the rule reports by the letter
// of the design (a class or aggregate local the engine counts as memory; a temporary bound to a reference). OLD: no old
// engine for this annotation.
#include "malterlib-actor-phase.h"
#include "malterlib-not-given-back.h"
namespace NNgbStores
{
	struct CE { int m_V = 0; };
	struct CKey { CE *m_p = nullptr; int m_i = 0; };
	struct CPlainKey { CE *m_p; int m_i; };
	struct CStrL { char *m_pData = nullptr; CStrL() = default; CStrL(CStrL const &_o); void f_Lower(); };
	struct CHandle { CE *m_p; CHandle(CE *_p) : m_p(_p) {} };
	void fg_UseConstRef(CHandle const &_h);
	void fg_UseStr(CStrL const &_s);
	void fg_UseConst(CE const *_p);
	void fg_KeepConstRef(CKey const &_k);
	CE *fg_UndeclaredConst(CE const *_p);
	struct CConstFunctor { void operator () (CE const *_p) const; };
	void fg_Fill(CE *_p, CE **_ppOut);
	void fg_FillDeclared(DMibNotGivenBack CE *_p, CE **_ppOut);
	template <typename F> void fg_CallByValue(F f) { f(); }
	template <typename F> void fg_CallByRef(F &&f) { f(); }
	CE *g_pKept;
	int g_iKept;
	CE g_E;
	struct CHolder
	{
		CE *m_p;
		CHolder(DMibNotGivenBack CE *_p) : m_p(_p) {} // W a constructor keeps it in its object
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:42: warning: 'CHolder' is declared not to give back what '_p' is given (DMibNotGivenBack), but here it {{.*}}
		CHolder(DMibNotGivenBack CE *_p, int) : m_p(nullptr) { (void)_p; } // C a constructor that doesn't keep it
	};
	struct CMap
	{
		CE *mp_pLast = nullptr;
		CKey mp_LastKey;
		int mp_iLast = 0;
		CE *f_Find(DMibNotGivenBack CKey const &_Key) const;
		void f_RememberConst(CE const *_p) const;
		CConstFunctor m_FunctorConst;
		CE *f_Find(DMibNotGivenBack CKey const &_Key);

		CE *f_S01(DMibNotGivenBack CKey const &_Key) { mp_pLast = _Key.m_p; return &g_E; } // W into a member
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:61: warning: 'f_S01' is declared not to give back what '_Key' is given (DMibNotGivenBack), but here it {{.*}}
		CE *f_S02(DMibNotGivenBack CKey const &_Key) { g_pKept = _Key.m_p; return &g_E; } // W into a global
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:60: warning: 'f_S02' is declared not to give back what '_Key' is given (DMibNotGivenBack), but here it {{.*}}
		CE *f_S03(DMibNotGivenBack CKey const &_Key) { mp_LastKey = _Key; return &g_E; } // W the key copied into a member
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:63: warning: 'f_S03' is declared not to give back what '_Key' is given (DMibNotGivenBack), but here it {{.*}}
		CE *f_S04(DMibNotGivenBack CKey &_Key) { _Key.m_p = &_Key.m_p[1]; return &g_E; } // W into the argument itself
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:55: warning: 'f_S04' is declared not to give back what '_Key' is given (DMibNotGivenBack), but here it {{.*}}
		CE *f_S05(DMibNotGivenBack CKey const &_Key) { (void)new CKey{_Key.m_p, 0}; return &g_E; } // W into the heap
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:65: warning: 'f_S05' is declared not to give back what '_Key' is given (DMibNotGivenBack), but here it {{.*}}
		CE *f_S06(DMibNotGivenBack CKey const &_Key) { if (_Key.m_i) throw _Key.m_p; return &g_E; } // W thrown
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:70: warning: 'f_S06' is declared not to give back what '_Key' is given (DMibNotGivenBack), but here it {{.*}}
		CE *f_S07(DMibNotGivenBack CKey const &_Key) { CE *p = nullptr; fg_Fill(_Key.m_p, &p); return &g_E; } // W a callee given a view it can write through
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:75: warning: 'f_S07' is declared not to give back what '_Key' is given (DMibNotGivenBack), but here it {{.*}}
		CE *f_S08(DMibNotGivenBack CKey const &_Key) { fg_CallByValue([&] { g_pKept = _Key.m_p; }); return &g_E; } // W a closure holding it given by value
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:66: warning: 'f_S08' is declared not to give back what '_Key' is given (DMibNotGivenBack), but here it {{.*}}
		CE *f_S09(DMibNotGivenBack CKey const &_Key) { fg_CallByRef([&] { g_pKept = _Key.m_p; }); return &g_E; } // W a closure holding it given by reference
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:64: warning: 'f_S09' is declared not to give back what '_Key' is given (DMibNotGivenBack), but here it {{.*}}
		CE *f_S10(DMibNotGivenBack CKey const &_Key) { auto f = [&] { g_pKept = _Key.m_p; }; f(); return &g_E; } // W a local closure holding it
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:60: warning: 'f_S10' is declared not to give back what '_Key' is given (DMibNotGivenBack), but here it {{.*}}
		CE *f_S11(DMibNotGivenBack CKey const &_Key) { [&] { g_pKept = _Key.m_p; }(); return &g_E; } // W a lambda called in place storing it
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:66: warning: 'f_S11' is declared not to give back what '_Key' is given (DMibNotGivenBack), but here it {{.*}}
		void f_S12(DMibNotGivenBack CKey const &_Key) { g_pKept = _Key.m_p; } // W a function returning nothing
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:61: warning: 'f_S12' is declared not to give back what '_Key' is given (DMibNotGivenBack), but here it {{.*}}
		bool f_S13(DMibNotGivenBack CKey const &_Key) { g_pKept = _Key.m_p; return true; } // W a function returning a truth value
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:61: warning: 'f_S13' is declared not to give back what '_Key' is given (DMibNotGivenBack), but here it {{.*}}
		CE *f_S14(DMibNotGivenBack CE *_p) { CE *q = nullptr; CE **pq = &q; *pq = _p; (void)q; return &g_E; } // W a local whose address is taken
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:77: warning: 'f_S14' is declared not to give back what '_p' is given (DMibNotGivenBack), but here it ma{{.*}}
		CE *f_S15(DMibNotGivenBack CE *_p) { g_pKept = NMib::fg_Forward<CE *&>(_p); return &g_E; } // W through a recognised forward
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:50: warning: 'f_S15' is declared not to give back what '_p' is given (DMibNotGivenBack), but here it ma{{.*}}

		CE *f_C01(DMibNotGivenBack CKey const &_Key) { return [&] { return _Key.m_i ? &g_E : nullptr; }(); } // C a lambda called in place that reads it
		CE *f_C02(DMibNotGivenBack CKey const &_Key) { return f_Find(_Key); } // C another lookup declared so, non-const
		CE *f_C03(DMibNotGivenBack CKey const &_Key) { mp_pLast = f_Find(_Key); return mp_pLast; } // C what the lookup finds kept in a member
		CE *f_C04(DMibNotGivenBack CPlainKey const &_Key) { CPlainKey Local = _Key; (void)Local; return &g_E; } // C a copy in a local whose address is never taken
		CE *f_C05(DMibNotGivenBack CKey const &_Key) { mp_iLast = _Key.m_i; g_iKept = _Key.m_i; return &g_E; } // C a number from it kept
		CE *f_C06(DMibNotGivenBack CKey const &_Key) { CE *p = nullptr; fg_FillDeclared(_Key.m_p, &p); g_pKept = p; return p; } // C a callee declared so writes only its own
		CE *f_C07(DMibNotGivenBack CKey const &_Key) { fg_UseConst(_Key.m_p); return &g_E; } // C a callee given a view to const (stated: one that keeps it in its own state isn't seen)
		// THE STATED LIMIT, decided (CONTRACTS.md §2.3, after the audit of the three rules before acceptance): a callee that
		// isn't declared so and is given only a view to CONST of what the argument designates is trusted not to keep it
		// where it can be read after the call (comparators, hashes, the key's own const member functions); each of these
		// may keep it, none is reported (reviews/audit-three-rules-1 F-C1).
		CE *f_C10(DMibNotGivenBack CE *_p) { fg_UseConst(_p); return &g_E; } // C stated limit: a free function given a pointer to const
		CE *f_C11(DMibNotGivenBack CKey const &_Key) { fg_KeepConstRef(_Key); return &g_E; } // C stated limit: a reference to const
		CE *f_C12(DMibNotGivenBack CKey const &_Key) const { f_RememberConst(_Key.m_p); return &g_E; } // C stated limit: a const member function of the object
		CE *f_C13(DMibNotGivenBack CE *_p) { m_FunctorConst(_p); return &g_E; } // C stated limit: a const call operator
		CE *f_C14(DMibNotGivenBack CE *_p) { return fg_UndeclaredConst(_p); } // W a derived RESULT of such a callee is still derived
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:47: warning: 'f_C14' is declared not to give back what '_p' is given (DMibNotGivenBack), but what it re{{.*}}
		CE *f_C08(DMibNotGivenBack CKey const &_Key) { CE *p = _Key.m_p; p = &g_E; g_pKept = p; return p; } // W a local is proven by ALL its stores (the rule for locals, SOLVER.md §9g), not by the one that reaches the store
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:88: warning: 'f_C08' is declared not to give back what '_Key' is given (DMibNotGivenBack), but here it {{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:98: warning: 'f_C08' is declared not to give back what '_Key' is given (DMibNotGivenBack), but what it {{.*}}
		CE *f_C09(DMibNotGivenBack CE *_p) { CE *q = nullptr; if (_p) q = &g_E; g_pKept = q; return q; } // C decided by it, not derived

		// Correct code the rule reports by the letter of design (c): a class or aggregate local that the engine counts as
		// memory (it has a constructor of its own or default member initializers, which can take its address), and a
		// temporary bound to a reference (its address is taken). For the coordinator (REDESIGN-STATE.md, Assignment 35).
		CE *f_L01(DMibNotGivenBack CKey const &_Key) { CKey Local = _Key; (void)Local; return &g_E; } // W by the letter: an aggregate with default member initializers
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:63: warning: 'f_L01' is declared not to give back what '_Key' is given (DMibNotGivenBack), but here it {{.*}}
		CE *f_L02(DMibNotGivenBack CStrL const &_Key) { CStrL Copy = _Key; Copy.f_Lower(); fg_UseStr(Copy); return &g_E; } // W by the letter: a class with a constructor
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:64: warning: 'f_L02' is declared not to give back what '_Key' is given (DMibNotGivenBack), but here it {{.*}}
		CE *f_L03(DMibNotGivenBack CKey const &_Key) { fg_UseConstRef(CHandle(_Key.m_p)); return &g_E; } // W by the letter: a temporary bound to a reference
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:73: warning: 'f_L03' is declared not to give back what '_Key' is given (DMibNotGivenBack), but here it {{.*}}
	};
}
