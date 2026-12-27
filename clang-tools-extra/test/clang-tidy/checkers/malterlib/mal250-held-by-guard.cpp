// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: false}}" -- -fblocks -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=,ON %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -fblocks -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: false}}" -- -fblocks -DGUARD_DECLARED -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=,ON %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -fblocks -DGUARD_DECLARED -I %S/Inputs

// A local pointer that is returned as a part, and that closures of scope guards refer to: the guards' class keeps what it holds within itself and runs it at its end (DMibKeepsContentWithin, DMibEndRunsContent), so what the closures do with the pointer is done in this body. W: reported; C: clean.
#include "malterlib-scope-guard.h"
#include "malterlib-runs-in-place.h"
inline void *operator new(__SIZE_TYPE__, void *_p) noexcept { return _p; }
#define DMibNotGivenBack [[clang::annotate("malterlib-not-given-back")]]
#define PART DMibReturnsPart()
#define REACH DMibReturnsReachable()
#define G NGuard::g_OnScopeExit /
struct CK { ~CK(); int m_n; void f_Keep() const; void f_Touch(); CK *f_Me() const; }; struct CD { DMibOwnedPart CK *m_pKs; int m_n; union { int m_u; CK *m_pU; }; }; struct CTwo { CK &m_a; CK &m_b; bool m_bNew; }; struct CTmp { CTmp(); ~CTmp(); CK *m_p; }; struct CPair { CK *a; CK *b; };
extern "C" int setjmp(int *) __attribute__((returns_twice)); extern int g_Jump[64]; extern CK *g_p; extern CK const *g_pc; extern CK **g_pp; extern int g_n; extern long g_l; extern bool g_b; void fg_May(); void fg_Keep(DMibKeepsArgument CK *_p); void fg_Any(CK *_p); void fg_ToConst(CK const *_p); void fg_Ref(CK *const &_p); bool fg_Odd(int _i); int fg_Num(int const &_i); CK *fg_Id(CK *_p); void fg_NoKeep(DMibNotGivenBack CK const *_p); void fg_Var(...);
template <typename F> void fg_Take(F &&_f); template <typename F> F fg_Same(F _f); template <typename F> void fg_RunIn(DMibRunsGivenFunctionInPlace F &&_f); struct CAnyF { template <typename F> CAnyF(DMibKeepsArgument F &&_f); }; extern CAnyF g_Any;
struct CErased { template <typename F> CErased(DMibKeepsCopyOfArgument F &&_f); CErased(CErased &&); CErased &operator = (CErased &&); ~CErased(); void operator () (); void *m_p; };
struct CSt { static void operator () (CK *_p, CK const *_q) { g_p = _p; } static int operator [] (CK *_p, CK const *_q) { g_p = _p; return 0; } };
template <typename F> struct TCNoWords { F m_f; ~TCNoWords() { m_f(); } void f_Clear(); }; template <typename F> TCNoWords<F> fg_NoWords(DMibResultHoldsCopyOfArgument F _f);
template <typename F> struct DMibKeepsContentWithin TCOnlyWithin { F m_f; }; template <typename F> TCOnlyWithin<F> fg_OnlyWithin(DMibResultHoldsCopyOfArgument F _f);
template <typename F> struct DMibEndRunsContent TCOnlyRuns { F m_f; ~TCOnlyRuns() { m_f(); } }; template <typename F> TCOnlyRuns<F> fg_OnlyRuns(DMibResultHoldsCopyOfArgument F _f);
template <typename F> NGuard::TCOnScopeExit<F> fg_NoCopyWord(F &&_f); template <typename F> NGuard::TCOnScopeExit<F> fg_AlsoKeeps(DMibKeepsArgument DMibResultHoldsCopyOfArgument F &&_f); template <typename T> void fg_Undeclared(T &_t);
extern void *g_pAny2; template <typename F> struct DMibKeepsContentWithin DMibEndRunsContent TCOpen { TCOpen(F &&_f); TCOpen(TCOpen &&); ~TCOpen(); TCOpen &f_Self(); F m_f; }; template <typename F> TCOpen<F> fg_Open(DMibResultHoldsCopyOfArgument F &&_f); template <typename T> void fs_Look(T &_t);
template <typename F> struct TCDerived : NGuard::TCOnScopeExit<F> { using NGuard::TCOnScopeExit<F>::TCOnScopeExit; F *f_Take(); }; template <typename F> TCDerived<F> fg_Derived(DMibResultHoldsCopyOfArgument F &&_f);
// Classes with both words, and what their members' and their bases' classes say.
template <typename F> struct TCLeaks { F m_f; void operator () () { m_f(); } ~TCLeaks() { g_Any = CAnyF(m_f); } }; template <typename F> struct DMibEndRunsContent TCRunsLeaks { F m_f; ~TCRunsLeaks() { m_f(); g_Any = CAnyF(m_f); } };
#define BOTH DMibKeepsContentWithin DMibEndRunsContent
#define MAKER(N) template <typename F> N<F> fg_##N(DMibResultHoldsCopyOfArgument F &&_f) { return N<F>(NMib::fg_Move(_f)); }
template <typename F> struct BOTH TCHeld { TCHeld(F &&_f) : m_f(NMib::fg_Move(_f)) {} ~TCHeld() { m_f(); } F m_f; int m_n; }; MAKER(TCHeld)
template <typename F> struct BOTH TCMember { TCMember(F &&_f) : m_h{NMib::fg_Move(_f)} {} ~TCMember() { m_h(); } TCLeaks<F> m_h; }; MAKER(TCMember)
template <typename F> struct BOTH TCMemberRuns { TCMemberRuns(F &&_f) : m_h{NMib::fg_Move(_f)} {} TCRunsLeaks<F> m_h; }; MAKER(TCMemberRuns)
template <typename F> struct BOTH TCBaseRuns : TCRunsLeaks<F> { TCBaseRuns(F &&_f) : TCRunsLeaks<F>{NMib::fg_Move(_f)} {} }; MAKER(TCBaseRuns)
template <typename F> struct BOTH TCDeep { TCDeep(F &&_f) : m_h(NMib::fg_Move(_f)) {} TCMember<F> m_h; }; MAKER(TCDeep)
template <typename F> struct BOTH TCMemberHeld { TCMemberHeld(F &&_f) : m_h(NMib::fg_Move(_f)) {} TCHeld<F> m_h; }; MAKER(TCMemberHeld)
template <typename F> struct BOTH TCBaseHeld : TCHeld<F> { TCBaseHeld(F &&_f) : TCHeld<F>(NMib::fg_Move(_f)) {} }; MAKER(TCBaseHeld)
template <typename F> struct BOTH TCPointer { TCPointer(F &&_f) : m_f(NMib::fg_Move(_f)), m_p(nullptr) {} ~TCPointer() { m_f(); } F m_f; void *m_p; }; MAKER(TCPointer)
template <typename F> TCHeld<F> fg_ByAnother(DMibResultHoldsCopyOfArgument F &&_f) { return fg_TCHeld(NMib::fg_Move(_f)); }
template <typename F> struct BOTH TCGives { TCGives(F &&_f) : m_f(NMib::fg_Move(_f)) { f_S(_f); } ~TCGives() { m_f(); } void f_S(F &_f) { g_Any = CAnyF(_f); } F m_f; }; MAKER(TCGives) // W the constructor gives its argument to a function of the class, which keeps a copy of it
// CHECK-MESSAGES: :[[@LINE-1]]:92: warning: 'TCGives<{{.*}}>' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'TCGives' that, or an address of the object, is given here to parameter 1 of 'f_S', which doesn{{.*}}
template <typename F> struct BOTH TCBits { TCBits(F &&_f) : m_f(NMib::fg_Move(_f)) {} ~TCBits() { m_f(); } void f_X() { g_l = __builtin_bit_cast(long, &m_f); } F m_f; }; MAKER(TCBits) // W its address as a number, by its bits
// CHECK-MESSAGES: :[[@LINE-1]]:127: warning: 'TCBits<{{.*}}>' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'f_X' that, or an address of the object, is put here where it isn't followed; keep it in the object, or only run it there
// A base, or a member that holds a number alone, gets at the object around it by a cast.
extern void *g_pAny3; struct CPairN { int m_a; long m_b = 3; }; struct CTag { }; struct CTagD { CTagD() = default; CTagD(CTagD const &) = delete; }; struct CTagF { int f() const; }; struct CTagFriend { friend void fg_Friend(CTagFriend &); }; struct CTagVirtual { virtual void f(); }; struct CTagIn { CTagF m_t; };
template <typename F> struct BOTH TCB1; template <typename F> struct TCB1Base { void operator () () { g_Any = CAnyF(static_cast<TCB1<F> *>(this)->m_f); } }; template <typename F> struct BOTH TCB1 : TCB1Base<F> { TCB1(F &&_f) : m_f(NMib::fg_Move(_f)) {} ~TCB1() { m_f(); } F m_f; }; MAKER(TCB1)
template <typename F> struct BOTH TCB2; template <typename F> struct TCB2Base { TCB2Base() { g_pAny3 = static_cast<TCB2<F> *>(this); } }; template <typename F> struct BOTH TCB2 : TCB2Base<F> { TCB2(F &&_f) : m_f(NMib::fg_Move(_f)) {} ~TCB2() { m_f(); } F m_f; }; MAKER(TCB2)
template <typename F> struct BOTH TCB3; template <typename F> struct TCB3Base { ~TCB3Base(); }; template <typename F> struct BOTH TCB3 : TCB3Base<F> { TCB3(F &&_f) : m_f(NMib::fg_Move(_f)) {} ~TCB3() { m_f(); } F m_f; }; MAKER(TCB3)
template <typename F> struct BOTH TCB4; template <typename F> struct TCB4Base { int m_n = (g_pAny3 = static_cast<TCB4<F> *>(this), 1); }; template <typename F> struct BOTH TCB4 : TCB4Base<F> { TCB4(F &&_f) : m_f(NMib::fg_Move(_f)) {} ~TCB4() { m_f(); } F m_f; }; MAKER(TCB4)
template <typename F> struct BOTH TCB5; template <typename F> struct TCB5Member { char m_c; void operator () () { g_Any = CAnyF(reinterpret_cast<TCB5<F> *>(this)->m_f); } }; template <typename F> struct BOTH TCB5 { TCB5(F &&_f) : m_f(NMib::fg_Move(_f)) {} ~TCB5() { m_c(); m_f(); } TCB5Member<F> m_c; F m_f; }; MAKER(TCB5)
template <typename F> struct BOTH TCB6 { TCB6(F &&_f) : m_h(NMib::fg_Move(_f)) {} TCB1<F> m_h; }; MAKER(TCB6)
template <typename F, typename T> struct BOTH TCWithBase : T { TCWithBase(F &&_f) : m_f(NMib::fg_Move(_f)) {} ~TCWithBase() { m_f(); } F m_f; }; template <typename T, typename F> TCWithBase<F, T> fg_WithBase(DMibResultHoldsCopyOfArgument F &&_f) { return TCWithBase<F, T>(NMib::fg_Move(_f)); }
template <typename F, typename T> struct BOTH TCWithMember { TCWithMember(F &&_f) : m_f(NMib::fg_Move(_f)) {} ~TCWithMember() { m_f(); } F m_f; T m_t; }; template <typename T, typename F> TCWithMember<F, T> fg_WithMember(DMibResultHoldsCopyOfArgument F &&_f) { return TCWithMember<F, T>(NMib::fg_Move(_f)); }
struct CMap { DMibOwnedPart CK *mp_pKeys; DMibOwnedPart CK *mp_pValues; DMibOwnedPart CD *mp_pD; int mp_n; void *mp_pAny; static bool fsp_Odd(int _i); static int fsp_Slot(int _i, int _n); void fp_Grow(); void fp_Keep(CK *_p);
	// The framework's shapes: a packed map's insert.
	PART CTwo a01(int _i) { while (true) { auto *pD = mp_pD; if (_i > 3) return {pD->m_pKs[_i], pD->m_pKs[_i + 1], false}; int Count = pD->m_n; auto *pKeys = mp_pKeys; auto *pValues = mp_pValues; int iSlot = Count ? fsp_Slot(_i, Count) : 0; if (Count > 100) { fp_Grow(); continue; } // C
			auto InsertCleanup = G [&] { if (Count > 0) { if (fsp_Odd(_i)) { int nEnd = Count - _i; for (int i = 0; i < nEnd; ++i) { pKeys[iSlot + 1 + i].~CK(); pValues[iSlot + 1 + i].~CK(); } pD->m_n -= nEnd; } else pD->m_n -= (short)_i; } };
			new(&pKeys[iSlot]) CK(); auto KeyGuard = G [&] { pKeys[iSlot].~CK(); }; new(&pValues[iSlot]) CK(); KeyGuard.f_Clear(); InsertCleanup.f_Clear(); ++pD->m_n;
			if (Count > 50) { fp_Grow(); pD = mp_pD; return {pD->m_pKs[iSlot], pD->m_pKs[iSlot + 1], true}; } // C
			return {pKeys[iSlot], pValues[iSlot], true}; } } // C
	PART CK *a02() { CK *p = mp_pKeys; auto g = G [&] { p->m_n = 1; }; return p; } // C written through, a number
	PART CK *a03() { CK *p = mp_pKeys; auto g = G [&] { p->~CK(); }; fg_May(); g.f_Clear(); return p; } // C ended, where the rest throws
	PART CK *a04() { CK *p = mp_pKeys; auto g = NGuard::fg_OnScopeExit([&] { if (!p) return; ++p->m_n; }); return p; } // C by the function
	PART CK *a05() { CK *p = mp_pKeys; if (mp_n) { auto g = G [&] { CK *q = p; for (CK *e = q + 3; q != e; ++q) g_n += q->m_n; }; } return p; } // C a copy that is stepped; a guard of an inner scope
	PART CK *a06() { for (int i = 0; i < 9; ++i) { CK *p = mp_pKeys + i; auto g = G [&] { p->m_n = i; }; if (p->m_n) return p; } return nullptr; } // C made anew each round
	PART CK *a07() { CK *p = mp_pKeys; auto g = G [&] { g_b = p == g_p; g_b = p < g_p; g_b = p && !p; }; g(); if (g.f_IsValid()) fg_May(); return p; } // C compared; run early
	PART CK *a08() { CK *p = mp_pKeys; try { auto g = G [&] { p->m_n = 0; }; fg_May(); } catch (...) { return nullptr; } return p; } // C
	PART CK *a09() { CK *p = mp_pKeys; auto g = G [&] { p->m_n = 0; }; p = mp_pValues; return p; } // C this body points it elsewhere, in the object
	PART CK *a10() { CK *p = mp_pKeys; auto g = G [&] { p->m_n = 0; }; p = g_p; return p; } // W this body points it elsewhere
// CHECK-MESSAGES: :[[@LINE-1]]:85: warning: 'a10' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *a11(bool _b) { CK *p = mp_pKeys; auto g = _b ? G [&] { p->m_n = 0; } : throw 1; return p; } // C made on one way, which its end is on
	REACH CK *a12() { CK *p = mp_pKeys; auto g = G [&] { p->m_n = 1; }; return p; } // C
	PART CK *a13(int _n) { CK *p = mp_pKeys; switch (_n) { case 0: { auto g = G [&] { p->m_n = 1; }; return p; } default: break; } return p; } // C
	PART CK *a14(int _n) { CK *p = mp_pKeys; Again: auto g = G [&] { p->m_n = 1; }; if (_n--) goto Again; return p; } // C made again by a jump: its end is on the way
	PART CK *a15(int _n) { Again: CK *p = mp_pKeys; auto g = G [&] { p->m_n = 1; }; if (_n--) goto Again; return p; } // C both
	// What the closure does with the pointer.
	PART CK *b01() { CK *p = mp_pKeys; auto g = G [&] { p = g_p; }; return p; } // W pointed elsewhere
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: 'b01' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *b02() { CK *p = mp_pKeys; auto g = G [&] { ++p; }; return p; } // W stepped: the value is read before the guard ends, and it isn't told by that
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'b02' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *b03() { CK *p = mp_pKeys; auto g = G [&] { p += 2; }; g(); return p; } // W stepped, run before
// CHECK-MESSAGES: :[[@LINE-1]]:77: warning: 'b03' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *b04() { CK *p = mp_pKeys; auto g = G [&] { g_p = p; }; return p; } // W in a global
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: 'b04' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *b05() { CK *p = mp_pKeys; auto g = G [&] { mp_pAny = p; }; return p; } // W in the object
// CHECK-MESSAGES: :[[@LINE-1]]:77: warning: 'b05' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *b06() { CK *p = mp_pKeys; auto g = G [&] { fg_Keep(p); }; return p; } // W to a keeper
// CHECK-MESSAGES: :[[@LINE-1]]:76: warning: 'b06' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *b07() { CK *p = mp_pKeys; auto g = G [&] { fg_Any(p); }; return p; } // W to what declares nothing
// CHECK-MESSAGES: :[[@LINE-1]]:75: warning: 'b07' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *b08() { CK *p = mp_pKeys; auto g = G [&] { fg_ToConst(p); }; return p; } // W to const, which says nothing of keeping
// CHECK-MESSAGES: :[[@LINE-1]]:79: warning: 'b08' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *b09() { CK *p = mp_pKeys; auto g = G [&] { p->f_Keep(); }; return p; } // W a const member function
// CHECK-MESSAGES: :[[@LINE-1]]:77: warning: 'b09' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *b10() { CK *p = mp_pKeys; auto g = G [&] { p->f_Touch(); }; return p; } // W a member function
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: 'b10' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *b11() { CK *p = mp_pKeys; auto g = G [&] { g_p = p->f_Me(); }; return p; } // W given back by one
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: 'b11' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *b12() { CK *p = mp_pKeys; auto g = G [&] { g_p = ({ p; }); }; return p; } // W a statement expression's value
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: 'b12' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *b13() { CK *p = mp_pKeys; auto g = G [&] { CSt{}(p, nullptr); }; return p; } // W a static call operator
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: 'b13' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *b14() { CK *p = mp_pKeys; auto g = G [&] { CSt{}[p, nullptr]; }; return p; } // W a static subscript
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: 'b14' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *b15() { CK *p = mp_pKeys; auto g = G [&] { [](CK *q, CK const *) static { g_p = q; }(p, nullptr); }; return p; } // W a static closure
// CHECK-MESSAGES: :[[@LINE-1]]:119: warning: 'b15' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *b16() { CD *p = mp_pD; auto g = G [&] { g_p = p->m_pKs; }; return p->m_pKs; } // W what it leads to, in a global
// CHECK-MESSAGES: :[[@LINE-1]]:77: warning: 'b16' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *b17() { CD *p = mp_pD; auto g = G [&] { p->m_pKs = g_p; }; return p->m_pKs; } // W what it leads to, replaced
// CHECK-MESSAGES: :[[@LINE-1]]:77: warning: 'b17' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *b18() { CK *p = mp_pKeys; auto g = G [&] { g_pp = &p; }; return p; } // W its address
// CHECK-MESSAGES-ON: :[[@LINE-1]]:61: warning: 'p' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where it can be read after 'p' ends, or captured by a clo{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:75: warning: 'b18' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *b19() { CK *p = mp_pKeys; auto g = G [&] { fg_Ref(p); }; return p; } // W by reference
// CHECK-MESSAGES: :[[@LINE-1]]:75: warning: 'b19' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *b20() { CK *p = mp_pKeys; auto g = G [&] { CK *&r = p; r = g_p; }; return p; } // W by another name
// CHECK-MESSAGES: :[[@LINE-1]]:85: warning: 'b20' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *b21() { CK *p = mp_pKeys; auto g = G [&] { auto f = [&] { p = g_p; }; f(); }; return p; } // W by a closure in it
// CHECK-MESSAGES: :[[@LINE-1]]:96: warning: 'b21' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *b22() { CK *p = mp_pKeys; auto g = G [&] { fg_Take([&] { p->m_n = 1; }); }; return p; } // W to a closure that is given on
// CHECK-MESSAGES-ON: :[[@LINE-1]]:63: warning: 'p' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where it can be read after 'p' ends, or captured by a clo{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:94: warning: 'b22' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *b23() { CK *p = mp_pKeys; auto g = G [&] { *(long *)&p = 5; }; return p; } // W by its bytes
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: 'b23' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *b24() { CK *p = mp_pKeys; auto g = G [&] { ((char *)&p)[0] = 1; }; return p; } // W by one of them
// CHECK-MESSAGES: :[[@LINE-1]]:85: warning: 'b24' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *b25() { CK *p = mp_pKeys; auto g = G [&] { g_l = (long)p; }; return p; } // W as a number
// CHECK-MESSAGES: :[[@LINE-1]]:79: warning: 'b25' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *b26() { CK *p = mp_pKeys; auto g = G [&] { g_l = p - (CK *)nullptr; }; return p; } // W as a distance
// CHECK-MESSAGES: :[[@LINE-1]]:89: warning: 'b26' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *b27() { CK *p = mp_pKeys; auto g = G [&] { static CK *s = p; (void)s; }; return p; } // W in a static local
// CHECK-MESSAGES: :[[@LINE-1]]:91: warning: 'b27' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *b28() { CK *p = mp_pKeys; auto g = G [&] { throw p; }; return p; } // W thrown
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: 'b28' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *b29() { CK *p = mp_pKeys; auto g = G [&] { __builtin_memcpy(&p, &g_p, sizeof(p)); }; return p; } // W copied over
// CHECK-MESSAGES: :[[@LINE-1]]:103: warning: 'b29' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *b30() { CK *p = mp_pKeys; auto g = G [&] { asm("" : "+r"(p)); }; return p; } // W assembly
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: 'b30' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *b31() { CK *p = mp_pKeys; auto g = G [&] { new CK *(p); }; return p; } // W on the heap
// CHECK-MESSAGES: :[[@LINE-1]]:77: warning: 'b31' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *b32() { CK *p = mp_pKeys; auto g = G [&] { delete p; }; return p; } // W freed
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: 'b32' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *b33() { CK *p = mp_pKeys; auto g = G [&] { CTmp t; t.m_p = p; }; return p; } // W in a local whose end can hand it on
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: 'b33' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *b34() { CK *p = mp_pKeys; CK *q = p; auto g = G [&] { p->m_n = 1; g_p = q; }; return p; } // W another name of it, handed on by the same closure
// CHECK-MESSAGES: :[[@LINE-1]]:96: warning: 'b34' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *b35() { CK *p = mp_pKeys; auto g = G [&] { return p; }; return p; } // W given by the closure
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: 'b35' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *b36() { CD *p = mp_pD; auto g = G [&] { p->m_u = 5; }; return p->m_pKs; } // W a member of a union
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: 'b36' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *b37() { CK *p = mp_pKeys; auto g = G [&] { fp_Keep(p); }; return p; } // W a member function of the object
// CHECK-MESSAGES: :[[@LINE-1]]:76: warning: 'b37' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *b38() { CK *p = mp_pKeys; auto g = G [&] { fg_Var(p); }; return p; } // W to an ellipsis
// CHECK-MESSAGES: :[[@LINE-1]]:75: warning: 'b38' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *b39() { CK *p = mp_pKeys; auto g = G [&, r = p] { g_p = r; p->m_n = 0; }; return p; } // W a copy of it
// CHECK-MESSAGES: :[[@LINE-1]]:92: warning: 'b39' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *b40() { CK *p = mp_pKeys; auto g = G [&r = p] { r = g_p; }; return p; } // W by a capture of another name
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: 'b40' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *b41() { CK *p = mp_pKeys; auto g = G [&] { void (*pf)(CK *) = fg_Any; pf(p); }; return p; } // W through a pointer to a function
// CHECK-MESSAGES: :[[@LINE-1]]:98: warning: 'b41' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *b42() { CK *p = mp_pKeys; auto g = G [&] { g_p = true ? p : nullptr; }; return p; } // W by a conditional
// CHECK-MESSAGES: :[[@LINE-1]]:90: warning: 'b42' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *b43() { CK *p = mp_pKeys; auto g = G [&] { CPair t{p, p}; g_p = t.a; }; return p; } // W by an aggregate
// CHECK-MESSAGES: :[[@LINE-1]]:90: warning: 'b43' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *b44() { CK *p = mp_pKeys; auto g = G [&] { __atomic_store_n(&p, g_p, 0); }; return p; } // W atomically
// CHECK-MESSAGES: :[[@LINE-1]]:94: warning: 'b44' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *b45() { CK *p = mp_pKeys; auto g = G [&] { fg_RunIn([&] { p = g_p; }); }; return p; } // W in a closure that is run in place
// CHECK-MESSAGES: :[[@LINE-1]]:92: warning: 'b45' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *b46() { CK *p = mp_pKeys; auto g = G [&]() mutable { p = nullptr; }; return p; } // W null
// CHECK-MESSAGES: :[[@LINE-1]]:87: warning: 'b46' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *b47() { CK *p = mp_pKeys; auto g = G [&] { auto [a, b] = CPair{p, p}; g_p = b; }; return p; } // W by a structured binding
// CHECK-MESSAGES: :[[@LINE-1]]:100: warning: 'b47' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *b48() { CK *p = mp_pKeys; auto g = G [&] { fg_NoKeep(p); }; return p; } // W known: declared to keep nothing: not asked yet
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: 'b48' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *b49() { CK *p = mp_pKeys; auto g = G [&] { CK *e = p; __atomic_compare_exchange_n(&p, &e, g_p, false, 0, 0); }; return p; } // W compared and exchanged
// CHECK-MESSAGES: :[[@LINE-1]]:130: warning: 'b49' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *b50() { CK *p = mp_pKeys; auto g = G [&] { __sync_bool_compare_and_swap(&p, p, g_p); }; return p; } // W the old form
// CHECK-MESSAGES: :[[@LINE-1]]:106: warning: 'b50' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *b51() { CK *p = mp_pKeys; auto g = G [&] { long n; __builtin_add_overflow((long)&p, 0L, &n); g_l = n; }; return p; } // W its address as a number
// CHECK-MESSAGES: :[[@LINE-1]]:123: warning: 'b51' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *b52() { CK *p = mp_pKeys; auto g = G [&] { CTwo t{*p, *p, true}; g_p = &t.m_a; }; return p; } // W held by a reference
// CHECK-MESSAGES: :[[@LINE-1]]:100: warning: 'b52' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *b53() { CK *p = mp_pKeys; auto g = G [&] { g_pc = p; }; return p; } // W as const
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: 'b53' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *b54() { CK *p = mp_pKeys; auto g = G [&](int _n = 1) { p->m_n = _n; }; return p; } // C a parameter that is a number
	PART CK *b55() { CK *p = mp_pKeys; auto g = G [&](CK *_q = nullptr) { g_p = _q; p->m_n = 1; }; g(p); return p; } // W given to it
// CHECK-MESSAGES: :[[@LINE-1]]:110: warning: 'b55' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *b56() { CK *p = mp_pKeys; auto g = G [&] { CK *e = nullptr; g_b = __atomic_compare_exchange_n(g_pp, &e, p, false, 0, 0); }; return p; } // W by an atomic that gives a bool, at a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:142: warning: 'b56' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *b57() { CK *p = mp_pKeys; auto g = G [&] { CK *e = nullptr; g_b = __atomic_compare_exchange(&g_p, &e, &p, false, 0, 0); }; return p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:141: warning: 'b57' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *b58() { CK *p = mp_pKeys; auto g = G [&] { g_l = __builtin_bit_cast(long, p); }; return p; } // W by its bits
// CHECK-MESSAGES: :[[@LINE-1]]:99: warning: 'b58' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *b59() { CK *p = mp_pKeys; int *q = &mp_n; auto g = G [&, q] { *q = p[1].m_n; g_n = q[2] + *q; int &r = mp_n; ++r; g_n = r; }; return p; } // C numbers by pointers and references
	// The guard.
	PART CK *d01() { CK *p = mp_pKeys; auto g = G [&] { p->m_n = 1; }; g_Any = CAnyF(NMib::fg_Move(g)); return p; } // W kept in a global
// CHECK-MESSAGES-ON: :[[@LINE-1]]:77: warning: 'p' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
// CHECK-MESSAGES: :[[@LINE-2]]:109: warning: 'd01' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *d02() { CK *p = mp_pKeys; auto g = G [&] { p->m_n = 1; }; auto h = NMib::fg_Move(g); return p; } // W known: moved to another local: not asked yet
// CHECK-MESSAGES: :[[@LINE-1]]:103: warning: 'd02' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *d03() { CK *p = mp_pKeys; auto g = G [&] { p->m_n = 1; }; fg_Undeclared(g); return p; } // W given to what declares nothing
// CHECK-MESSAGES: :[[@LINE-1]]:94: warning: 'd03' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *d04() { CK *p = mp_pKeys; auto g = G [&] { p->m_n = 1; }; auto *q = &g; (void)q; return p; } // W its address
// CHECK-MESSAGES: :[[@LINE-1]]:99: warning: 'd04' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *d05() { CK *p = mp_pKeys; auto g = G [&] { p->m_n = 1; }; auto f = [&] { g.f_Clear(); }; f(); return p; } // W known: in a closure
// CHECK-MESSAGES: :[[@LINE-1]]:112: warning: 'd05' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *d06() { CK *p = mp_pKeys; auto g = fg_NoWords([&] { p->m_n = 1; }); return p; } // W a class without the words
// CHECK-MESSAGES: :[[@LINE-1]]:86: warning: 'd06' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *d07() { CK *p = mp_pKeys; auto g = fg_OnlyWithin([&] { p->m_n = 1; }); return p; } // W with one of them
// CHECK-MESSAGES: :[[@LINE-1]]:89: warning: 'd07' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *d08() { CK *p = mp_pKeys; auto g = fg_OnlyRuns([&] { p->m_n = 1; }); return p; } // W with the other
// CHECK-MESSAGES: :[[@LINE-1]]:87: warning: 'd08' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *d09() { CK *p = mp_pKeys; auto g = fg_NoCopyWord([&] { p->m_n = 1; }); return p; } // W what makes it doesn't say that it holds the closure
// CHECK-MESSAGES-ON: :[[@LINE-1]]:61: warning: 'p' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where it can be read after 'p' ends, or captured by a clo{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:89: warning: 'd09' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *d10() { CK *p = mp_pKeys; auto g = fg_AlsoKeeps([&] { p->m_n = 1; }); return p; } // W and keeps it elsewhere
// CHECK-MESSAGES: :[[@LINE-1]]:88: warning: 'd10' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *d11() { CK *p = mp_pKeys; static auto g = G [&] { p->m_n = 1; }; return p; } // W a static guard
// CHECK-MESSAGES-ON: :[[@LINE-1]]:55: warning: 'p' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
// CHECK-MESSAGES: :[[@LINE-2]]:83: warning: 'd11' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *d12() { CK *p = mp_pKeys; auto *g = new auto(G [&] { p->m_n = 1; }); return p; } // W on the heap
// CHECK-MESSAGES-ON: :[[@LINE-1]]:58: warning: 'p' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
// CHECK-MESSAGES: :[[@LINE-2]]:87: warning: 'd12' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *d13() { CK *p = mp_pKeys; auto const &g = G [&] { p->m_n = 1; }; return p; } // W a temporary that a reference extends
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: 'd13' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *d14() { CK *p = mp_pKeys; auto g = fg_Derived([&] { p->m_n = 1; }); g.f_Take(); return p; } // W a class derived from it
// CHECK-MESSAGES: :[[@LINE-1]]:98: warning: 'd14' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *d15() { CK *p = mp_pKeys; auto g = fg_Same(G [&] { p->m_n = 1; }); return p; } // W given on where it is made
// CHECK-MESSAGES: :[[@LINE-1]]:85: warning: 'd15' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *d16() { CK *p = mp_pKeys; auto f = [&] { p->m_n = 1; }; auto g = G NMib::fg_Move(f); return p; } // W known: a closure with a name
// CHECK-MESSAGES-ON: :[[@LINE-1]]:47: warning: 'p' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where it can be read after 'p' ends, or captured by a clo{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:103: warning: 'd16' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *d17() { CK *p = mp_pKeys; auto g = G [&] { p->m_n = 1; }; g.~TCOnScopeExit(); new (&g) decltype(g)(NMib::fg_Move(g)); return p; } // W ended by hand
// CHECK-MESSAGES: :[[@LINE-1]]:136: warning: 'd17' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *d18() { CK *p = mp_pKeys; fg_Take([&] { p->m_n = 1; }); return p; } // W no guard
// CHECK-MESSAGES-ON: :[[@LINE-1]]:46: warning: 'p' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where it can be read after 'p' ends, or captured by a clo{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:74: warning: 'd18' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *d19() { CK *p = mp_pKeys; auto g = G [&] { p->m_n = 1; }; auto &r = g; r.f_Clear(); return p; } // C by a reference to it
	PART CK *d20() { CK *p = mp_pKeys; auto g = G [&] { p->m_n = 1; }; fg_Take([&] { p->m_n = 2; }); return p; } // W one of two
// CHECK-MESSAGES-ON: :[[@LINE-1]]:78: warning: 'p' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where it can be read after 'p' ends, or captured by a clo{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:106: warning: 'd20' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *d21() { CK *p = mp_pKeys; auto g = G [&] { p->m_n = 1; }; g_pp = (CK **)&g; return p; } // W its bytes
// CHECK-MESSAGES-ON: :[[@LINE-1]]:76: warning: 'g' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
// CHECK-MESSAGES-ON: :[[@LINE-2]]:76: warning: 'p' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
// CHECK-MESSAGES: :[[@LINE-3]]:94: warning: 'd21' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *d22() { CK *p = mp_pKeys; auto g = fg_Open([&] { p->m_n = 1; }); g_pAny2 = &g.m_f; return p; } // W its public member
// CHECK-MESSAGES-ON: :[[@LINE-1]]:55: warning: 'p' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where it can be read after 'p' ends, or captured by a clo{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:86: warning: 'g' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
// CHECK-MESSAGES-ON: :[[@LINE-3]]:86: warning: 'p' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
// CHECK-MESSAGES: :[[@LINE-4]]:101: warning: 'd22' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *d23() { CK *p = mp_pKeys; auto g = fg_Open([&] { p->m_n = 1; }); return p; } // C a class of the same words, only declared here
	PART CK *d24() { CK *p = mp_pKeys; auto g = fg_Open([&] { p->m_n = 1; }); g.f_Self(); return p; } // W known: a function that gives the object
// CHECK-MESSAGES: :[[@LINE-1]]:95: warning: 'd24' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *d25() { CK *p = mp_pKeys; auto g = fg_Open([&] { p->m_n = 1; }); fs_Look(g); return p; } // W a static function
// CHECK-MESSAGES-ON: :[[@LINE-1]]:55: warning: 'p' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where it can be read after 'p' ends, or captured by a clo{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:95: warning: 'd25' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *d26(bool _b) { CK *p = mp_pKeys; auto g = G [&] { p->m_n = 1; }; auto h = G [&] { p->m_n = 2; }; auto &r = _b ? g : g; (void)r; return p; } // W known: by a conditional
// CHECK-MESSAGES: :[[@LINE-1]]:146: warning: 'd26' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *d27() { CK *p = mp_pKeys; auto g = fg_TCHeld([&] { p->m_n = 1; }); return p; } // C a class that holds the closure, and a number
	PART CK *d28() { CK *p = mp_pKeys; auto g = fg_TCMember([&] { p->m_n = 1; }); return p; } // W in a member of a class that declares nothing
// CHECK-MESSAGES: :[[@LINE-1]]:87: warning: 'd28' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *d29() { CK *p = mp_pKeys; auto g = fg_TCMemberRuns([&] { p->m_n = 1; }); return p; } // W of one that is only declared to run it
// CHECK-MESSAGES: :[[@LINE-1]]:91: warning: 'd29' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *d30() { CK *p = mp_pKeys; auto g = fg_TCBaseRuns([&] { p->m_n = 1; }); return p; } // W in a base of such a class
// CHECK-MESSAGES: :[[@LINE-1]]:89: warning: 'd30' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *d31() { CK *p = mp_pKeys; auto g = fg_TCDeep([&] { p->m_n = 1; }); return p; } // W in a member of a class with both words, a member of which declares nothing
// CHECK-MESSAGES: :[[@LINE-1]]:85: warning: 'd31' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *d32() { CK *p = mp_pKeys; auto g = fg_TCMemberHeld([&] { p->m_n = 1; }); return p; } // C in a member of a class with both
	PART CK *d33() { CK *p = mp_pKeys; auto g = fg_TCBaseHeld([&] { p->m_n = 1; }); return p; } // C in a base of one
	PART CK *d34() { CK *p = mp_pKeys; auto g = fg_TCPointer([&] { p->m_n = 1; }); return p; } // W known: a member that is a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:88: warning: 'd34' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *d35() { CK *p = mp_pKeys; auto g = fg_ByAnother([&] { p->m_n = 1; }); return p; } // C made by another function that is declared so
	PART CK *d36() { CK *p = mp_pKeys; auto g = fg_TCGives([&] { p->m_n = 1; }); auto h = fg_TCBits([&] { p->m_n = 1; }); h.f_X(); return p; } // C reported in the bodies of the classes
	PART CK *d37() { CK *p = mp_pKeys; auto g = fg_TCB1([&] { p->m_n = 1; }); return p; } // W a base whose call operator keeps a copy of the closure
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: 'd37' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *d38() { CK *p = mp_pKeys; auto g = fg_TCB2([&] { p->m_n = 1; }); return p; } // W whose constructor keeps the address of the object
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: 'd38' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *d39() { CK *p = mp_pKeys; auto g = fg_TCB3([&] { p->m_n = 1; }); return p; } // W whose destructor is only declared
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: 'd39' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *d40() { CK *p = mp_pKeys; auto g = fg_TCB4([&] { p->m_n = 1; }); return p; } // W whose member is initialized by code that does
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: 'd40' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *d41() { CK *p = mp_pKeys; auto g = fg_TCB5([&] { p->m_n = 1; }); return p; } // W a member that holds a number and casts its own address
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: 'd41' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *d42() { CK *p = mp_pKeys; auto g = fg_TCB6([&] { p->m_n = 1; }); return p; } // W one level down, in a member of a class with both words
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: 'd42' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *d43() { CK *p = mp_pKeys; auto g = fg_WithBase<CTag>([&] { p->m_n = 1; }); return p; } // C a base without anything
	PART CK *d44() { CK *p = mp_pKeys; auto g = fg_WithBase<CTagD>([&] { p->m_n = 1; }); return p; } // C a base whose functions are the compiler's
	PART CK *d45() { CK *p = mp_pKeys; auto g = fg_WithBase<CPairN>([&] { p->m_n = 1; }); return p; } // C a base of numbers, one with an initializer
	PART CK *d46() { CK *p = mp_pKeys; auto g = fg_WithMember<CPairN>([&] { p->m_n = 1; }); return p; } // C a member of such a class
	PART CK *d47() { CK *p = mp_pKeys; auto g = fg_WithMember<CTag>([&] { p->m_n = 1; }); return p; } // C
	PART CK *d48() { CK *p = mp_pKeys; auto g = fg_WithBase<CTagF>([&] { p->m_n = 1; }); return p; } // W known: a base with a function
// CHECK-MESSAGES: :[[@LINE-1]]:94: warning: 'd48' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *d49() { CK *p = mp_pKeys; auto g = fg_WithMember<CTagF>([&] { p->m_n = 1; }); return p; } // W known: a member with one
// CHECK-MESSAGES: :[[@LINE-1]]:96: warning: 'd49' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *d50() { CK *p = mp_pKeys; auto g = fg_WithBase<CTagFriend>([&] { p->m_n = 1; }); return p; } // W known: a base with a friend function
// CHECK-MESSAGES: :[[@LINE-1]]:99: warning: 'd50' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *d51() { CK *p = mp_pKeys; auto g = fg_WithBase<CTagVirtual>([&] { p->m_n = 1; }); return p; } // W known: a base with a virtual one
// CHECK-MESSAGES: :[[@LINE-1]]:100: warning: 'd51' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *d52() { CK *p = mp_pKeys; auto g = fg_WithBase<CTagIn>([&] { p->m_n = 1; }); return p; } // W known: a base with a member that has one
// CHECK-MESSAGES: :[[@LINE-1]]:95: warning: 'd52' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	// Which ends first.
	PART CK *e01() { CK *s = mp_pKeys; NGuard::TCOnScopeExit<CErased> g(CErased([&] { s->m_n = 1; })); for (int i = 0; i < 3; ++i) { CK *p = mp_pKeys; g = NGuard::fg_OnScopeExit(CErased([&] { p->m_n = 1; })); if (i) return p; } return s; } // W put into a guard around the loop; and the other pointer, whose guard is assigned
// CHECK-MESSAGES: :[[@LINE-1]]:221: warning: 'e01' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:233: warning: 'e01' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *e02() { CK *p = mp_pKeys; auto g = G [&] { p->m_n = 1; }; CK **pp = &p; *pp = g_p; return p; } // W the pointer is changed through its address
// CHECK-MESSAGES: :[[@LINE-1]]:101: warning: 'e02' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *e03(PART CK *_p) { auto g = G [&] { _p->m_n = 1; }; return _p; } // W known: a parameter
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: 'e03' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *e04() { auto [a, b] = CPair{mp_pKeys, mp_pValues}; auto g = G [&] { a->m_n = 1; }; return a; } // W a structured binding
// CHECK-MESSAGES: :[[@LINE-1]]:101: warning: 'e04' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *e05() { static CK *p = mp_pKeys; auto g = G [&] { p = g_p; }; return p; } // W a static local
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: 'e05' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *e06() { CK *p = mp_pKeys; CK *&r = p; auto g = G [&] { r->m_n = 1; }; return p; } // C by a reference that was bound before
	PART CK *e08() { CK *p = mp_pKeys; CK *&r = p; auto g = G [&] { r = g_p; }; return p; } // W the same, pointed elsewhere
// CHECK-MESSAGES: :[[@LINE-1]]:85: warning: 'e08' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *e09() { CK *p = mp_pKeys; CK **pp = &p; auto &r = *pp; auto g = G [&r] { r->m_n = 1; }; return p; } // W bound to it by a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:106: warning: 'e09' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *e10() { thread_local CK *p = mp_pKeys; auto g = G [&] { p = g_p; }; return p; } // W a thread's
// CHECK-MESSAGES: :[[@LINE-1]]:86: warning: 'e10' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *e12() { CK *p = mp_pKeys; auto g = G [&] { p->m_n = 1; }; void (^b)() = ^{ g_n = p->m_n; }; b(); return p; } // C a block that has a copy of it
	PART CK *e13() { CK *p = mp_pKeys; auto g = G [&] { p->m_n = 1; }; if (setjmp(g_Jump)) return p; p = mp_pValues; return p; } // W a function that returns twice
// CHECK-MESSAGES: :[[@LINE-1]]:96: warning: 'e13' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:122: warning: 'e13' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *e14() { CK *p = mp_pKeys; auto g = G [&] { p->m_n = 1; }; auto h = G [&] { g_p = p; }; return p; } // W one of two guards
// CHECK-MESSAGES: :[[@LINE-1]]:105: warning: 'e14' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *e15() { CK *p; auto g = G [&] { p->m_n = 1; }; if (mp_n) p = mp_pKeys; return p; } // W read without a value
// CHECK-MESSAGES: :[[@LINE-1]]:89: warning: 'e15' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *e16() { CK *p = mp_pKeys; auto g = G [&] { p->m_n = 1; }; fg_Ref(p); return p; } // C lent by this body, to const
	PART CK *e17() { CK *a[2] = {mp_pKeys, mp_pValues}; auto g = G [&] { a[0]->m_n = 1; }; return a[0]; } // W an array of pointers
// CHECK-MESSAGES: :[[@LINE-1]]:96: warning: 'e17' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
	PART CK *e18(int _n) { switch (_n) { case 0: { CK *p = mp_pKeys; auto g = G [&] { p->m_n = 1; }; if (mp_n) break; return p; } case 1: { CK *p = mp_pValues; auto g = G [&] { p->m_n = 1; }; return p; } } return nullptr; } // C a guard in each case, that a jump leaves
	PART CK *e07() { CK *o = mp_pKeys; CK **pp = &o; { CK *p = mp_pKeys; pp = &p; auto g = G [&] { (*pp)->m_n = 1; }; if (mp_n) return p; } return o; } // W by a pointer to it
// CHECK-MESSAGES-ON: :[[@LINE-1]]:76: warning: 'p' ends with its scope, but what refers to it is kept here in 'pp', which is declared in a scope enclosing 'p''s and can be read after 'p' ends; keep it only in what ends no later than 'p'
// CHECK-MESSAGES: :[[@LINE-2]]:133: warning: 'e07' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:145: warning: 'e07' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
};

struct CMap2 { DMibOwnedPart CK *mp_p; PART auto f_Gives() { CK *p = mp_p; auto g = G [&] { p->m_n = 1; }; return g; } }; // W known: the guard is returned, not the pointer: DMibReturnsPart() of it
// CHECK-MESSAGES: :[[@LINE-1]]:115: warning: 'f_Gives' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is calle{{.*}}
