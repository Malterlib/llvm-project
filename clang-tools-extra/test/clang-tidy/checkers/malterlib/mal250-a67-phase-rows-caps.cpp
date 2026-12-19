// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Assignment 67 item 2 (the phase rows): a recursive callee's summary is its least fixed point (direct and mutual
// recursion: the second review's A8), what a summarized callee stores through a pointer or reference parameter is part
// of its summary (its out-parameters), and no cap of the solver turns a view of a followed member into `unknown`
// silently (A1): the target cap keeps the places the rows follow, the path limit doesn't cut a step by value into one,
// and a dereference past it into an object holding one refuses the root for the rule. W: reported, C: not.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
using CMap = TCMap<int, int>;

struct CDeep6 { DMibActorEntries(Destroy) CMap m_Items; };
struct CDeep5 { CDeep6 m_Next; };
struct CDeep4 { CDeep5 m_Next; };
struct CDeep3 { CDeep4 m_Next; };
struct CDeep2 { CDeep3 m_Next; };
struct CDeep1 { CDeep2 m_Next; };
struct CDeep0 { CDeep1 m_Next; };

struct CLink6 { DMibActorEntries(Destroy) CMap m_Items; };
struct CLink5 { CLink6 *m_pNext = nullptr; };
struct CLink4 { CLink5 *m_pNext = nullptr; };
struct CLink3 { CLink4 *m_pNext = nullptr; };
struct CLink2 { CLink3 *m_pNext = nullptr; };
struct CLink1 { CLink2 *m_pNext = nullptr; };
struct CLink0 { CLink1 *m_pNext = nullptr; };

struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) CMap mp_Items;
	DMibActorEntries(Destroy) CMap mp_Other;
	CDeep0 mp_Deep;
	CLink0 *mp_pLink = nullptr;
	CMap mp_M0;
	CMap mp_M1;
	CMap mp_M2;
	CMap mp_M3;
	CMap mp_M4;
	CMap mp_M5;
	CMap mp_M6;
	CMap mp_M7;
	CMap mp_M8;
	CMap mp_M9;
	CMap mp_M10;
	CMap mp_M11;
	CMap mp_M12;
	CMap mp_M13;
	CMap mp_M14;
	CMap mp_M15;
	CMap mp_M16;
	CMap mp_M17;
	CMap mp_M18;
	CMap mp_M19;
	CMap mp_M20;
	CMap mp_M21;
	CMap mp_M22;
	CMap mp_M23;
	CMap mp_M24;
	CMap mp_M25;
	CMap mp_M26;
	CMap mp_M27;
	CMap mp_M28;
	CMap mp_M29;
	CMap mp_M30;
	CMap mp_M31;
	CMap mp_M32;
	CMap mp_M33;
	CMap mp_M34;
	CMap mp_M35;
	CMap mp_M36;
	CMap mp_M37;
	CMap mp_M38;
	CMap mp_M39;
	CMap mp_M40;
	CMap mp_M41;
	CMap mp_M42;
	CMap mp_M43;
	CMap mp_M44;
	CMap mp_M45;
	CMap mp_M46;
	CMap mp_M47;
	CMap mp_M48;
	CMap mp_M49;
	CMap mp_M50;
	CMap mp_M51;
	CMap mp_M52;
	CMap mp_M53;
	CMap mp_M54;
	CMap mp_M55;
	CMap mp_M56;
	CMap mp_M57;
	CMap mp_M58;
	CMap mp_M59;
	CMap mp_M60;
	CMap mp_M61;
	CMap mp_M62;
	CMap mp_M63;
	CMap mp_M64;
	CMap mp_M65;
	CMap mp_M66;
	CMap mp_M67;
	CMap mp_M68;
	CMap mp_M69;

	// Recursion: the summary of fp_Rec and of fp_A / fp_B gives mp_Items only.
	CMap const &fp_Rec(int _n) const { return _n > 0 ? fp_Rec(_n - 1) : mp_Items; }
	CMap const &fp_A(int _n) const;
	CMap const &fp_B(int _n) const { return _n > 0 ? fp_A(_n - 1) : mp_Items; }
	void f_R1() { const_cast<CMap &>(fp_Rec(2)).f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: the const of a collection is cast away here, through a view the names rule can't follow to its name (names rule N1f)
	void f_R2() { const_cast<CMap &>(fp_A(2)).f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: the const of a collection is cast away here, through a view the names rule can't follow to its name (names rule N1f)
	// A recursive getter that gives the other member at its end.
	CMap const &fp_Down(int _n) const { return _n > 0 ? fp_Down(_n - 1) : mp_Other; }
	void f_R3() { const_cast<CMap &>(fp_Down(3)).f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: the const of a collection is cast away here, through a view the names rule can't follow to its name (names rule N1f)
	// Only read through: nothing.
	bool f_R4() const { return fp_Rec(1).f_FindEqual(1) != nullptr; } // C

	// Out-parameters: a getter storing a view to const through a reference or a pointer parameter.
	void fp_Get(CMap const *&_pOut) const { _pOut = &mp_Items; }
	void fp_GetPtr(CMap const **_ppOut) const { *_ppOut = &mp_Other; }
	void fp_GetRec(CMap const *&_pOut, int _n) const { if (_n > 0) fp_GetRec(_pOut, _n - 1); else _pOut = &mp_Items; }
	void f_O1() { CMap const *pItems = nullptr; fp_Get(pItems); const_cast<CMap *>(pItems)->f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: the const of a collection is cast away here, through a view the names rule can't follow to its name (names rule N1f)
	void f_O2() { CMap const *pItems = nullptr; fp_GetPtr(&pItems); const_cast<CMap *>(pItems)->f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: the const of a collection is cast away here, through a view the names rule can't follow to its name (names rule N1f)
	void f_O3() { CMap const *pItems = nullptr; fp_GetRec(pItems, 2); const_cast<CMap *>(pItems)->f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: the const of a collection is cast away here, through a view the names rule can't follow to its name (names rule N1f)
	bool f_O4() const { CMap const *pItems = nullptr; fp_Get(pItems); return pItems->f_FindEqual(1) != nullptr; } // C

	// The target cap (64 places): the followed member stays among the alternatives.
	void f_T1(int _i)
	{
		CMap *pItems = &mp_Items;
		if (_i == 1) pItems = &mp_M0; if (_i == 2) pItems = &mp_M1; if (_i == 3) pItems = &mp_M2; if (_i == 4) pItems = &mp_M3; if (_i == 5) pItems = &mp_M4; if (_i == 6) pItems = &mp_M5; if (_i == 7) pItems = &mp_M6; if (_i == 8) pItems = &mp_M7; if (_i == 9) pItems = &mp_M8; if (_i == 10) pItems = &mp_M9; if (_i == 11) pItems = &mp_M10; if (_i == 12) pItems = &mp_M11; if (_i == 13) pItems = &mp_M12; if (_i == 14) pItems = &mp_M13; if (_i == 15) pItems = &mp_M14; if (_i == 16) pItems = &mp_M15; if (_i == 17) pItems = &mp_M16; if (_i == 18) pItems = &mp_M17; if (_i == 19) pItems = &mp_M18; if (_i == 20) pItems = &mp_M19; if (_i == 21) pItems = &mp_M20; if (_i == 22) pItems = &mp_M21; if (_i == 23) pItems = &mp_M22; if (_i == 24) pItems = &mp_M23; if (_i == 25) pItems = &mp_M24; if (_i == 26) pItems = &mp_M25; if (_i == 27) pItems = &mp_M26; if (_i == 28) pItems = &mp_M27; if (_i == 29) pItems = &mp_M28; if (_i == 30) pItems = &mp_M29; if (_i == 31) pItems = &mp_M30; if (_i == 32) pItems = &mp_M31; if (_i == 33) pItems = &mp_M32; if (_i == 34) pItems = &mp_M33; if (_i == 35) pItems = &mp_M34; if (_i == 36) pItems = &mp_M35; if (_i == 37) pItems = &mp_M36; if (_i == 38) pItems = &mp_M37; if (_i == 39) pItems = &mp_M38; if (_i == 40) pItems = &mp_M39; if (_i == 41) pItems = &mp_M40; if (_i == 42) pItems = &mp_M41; if (_i == 43) pItems = &mp_M42; if (_i == 44) pItems = &mp_M43; if (_i == 45) pItems = &mp_M44; if (_i == 46) pItems = &mp_M45; if (_i == 47) pItems = &mp_M46; if (_i == 48) pItems = &mp_M47; if (_i == 49) pItems = &mp_M48; if (_i == 50) pItems = &mp_M49; if (_i == 51) pItems = &mp_M50; if (_i == 52) pItems = &mp_M51; if (_i == 53) pItems = &mp_M52; if (_i == 54) pItems = &mp_M53; if (_i == 55) pItems = &mp_M54; if (_i == 56) pItems = &mp_M55; if (_i == 57) pItems = &mp_M56; if (_i == 58) pItems = &mp_M57; if (_i == 59) pItems = &mp_M58; if (_i == 60) pItems = &mp_M59; if (_i == 61) pItems = &mp_M60; if (_i == 62) pItems = &mp_M61; if (_i == 63) pItems = &mp_M62; if (_i == 64) pItems = &mp_M63; if (_i == 65) pItems = &mp_M64; if (_i == 66) pItems = &mp_M65; if (_i == 67) pItems = &mp_M66; if (_i == 68) pItems = &mp_M67; if (_i == 69) pItems = &mp_M68; if (_i == 70) pItems = &mp_M69;
		pItems->f_Clear(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	}
	// The target cap of an OPEN cell (a local whose address is taken).
	void f_T2(int _i)
	{
		CMap *pItems = &mp_Items;
		CMap **ppItems = &pItems; // W [switch R3 section 10]
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is used here, through the variable that holds a pointer to it, in a way the names rule doesn't list (names rule N1f)
		if (_i == 1) pItems = &mp_M0; if (_i == 2) pItems = &mp_M1; if (_i == 3) pItems = &mp_M2; if (_i == 4) pItems = &mp_M3; if (_i == 5) pItems = &mp_M4; if (_i == 6) pItems = &mp_M5; if (_i == 7) pItems = &mp_M6; if (_i == 8) pItems = &mp_M7; if (_i == 9) pItems = &mp_M8; if (_i == 10) pItems = &mp_M9; if (_i == 11) pItems = &mp_M10; if (_i == 12) pItems = &mp_M11; if (_i == 13) pItems = &mp_M12; if (_i == 14) pItems = &mp_M13; if (_i == 15) pItems = &mp_M14; if (_i == 16) pItems = &mp_M15; if (_i == 17) pItems = &mp_M16; if (_i == 18) pItems = &mp_M17; if (_i == 19) pItems = &mp_M18; if (_i == 20) pItems = &mp_M19; if (_i == 21) pItems = &mp_M20; if (_i == 22) pItems = &mp_M21; if (_i == 23) pItems = &mp_M22; if (_i == 24) pItems = &mp_M23; if (_i == 25) pItems = &mp_M24; if (_i == 26) pItems = &mp_M25; if (_i == 27) pItems = &mp_M26; if (_i == 28) pItems = &mp_M27; if (_i == 29) pItems = &mp_M28; if (_i == 30) pItems = &mp_M29; if (_i == 31) pItems = &mp_M30; if (_i == 32) pItems = &mp_M31; if (_i == 33) pItems = &mp_M32; if (_i == 34) pItems = &mp_M33; if (_i == 35) pItems = &mp_M34; if (_i == 36) pItems = &mp_M35; if (_i == 37) pItems = &mp_M36; if (_i == 38) pItems = &mp_M37; if (_i == 39) pItems = &mp_M38; if (_i == 40) pItems = &mp_M39; if (_i == 41) pItems = &mp_M40; if (_i == 42) pItems = &mp_M41; if (_i == 43) pItems = &mp_M42; if (_i == 44) pItems = &mp_M43; if (_i == 45) pItems = &mp_M44; if (_i == 46) pItems = &mp_M45; if (_i == 47) pItems = &mp_M46; if (_i == 48) pItems = &mp_M47; if (_i == 49) pItems = &mp_M48; if (_i == 50) pItems = &mp_M49; if (_i == 51) pItems = &mp_M50; if (_i == 52) pItems = &mp_M51; if (_i == 53) pItems = &mp_M52; if (_i == 54) pItems = &mp_M53; if (_i == 55) pItems = &mp_M54; if (_i == 56) pItems = &mp_M55; if (_i == 57) pItems = &mp_M56; if (_i == 58) pItems = &mp_M57; if (_i == 59) pItems = &mp_M58; if (_i == 60) pItems = &mp_M59; if (_i == 61) pItems = &mp_M60; if (_i == 62) pItems = &mp_M61; if (_i == 63) pItems = &mp_M62; if (_i == 64) pItems = &mp_M63; if (_i == 65) pItems = &mp_M64; if (_i == 66) pItems = &mp_M65; if (_i == 67) pItems = &mp_M66; if (_i == 68) pItems = &mp_M67; if (_i == 69) pItems = &mp_M68; if (_i == 70) pItems = &mp_M69;
		(*ppItems)->f_Clear(); // C [switch R2: reported where the rule puts it]
	}
	// An object with more cells than the solver keeps (CellCountLimit): memory, its places still named.
	void f_C1() { struct { CMap *m_Ptrs[300]; } Big{}; Big.m_Ptrs[1] = &mp_Items; Big.m_Ptrs[1]->f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is stored here into 'm_Ptrs', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	// The path limit: steps by value into the followed member aren't cut.
	void f_P1() { mp_Deep.m_Next.m_Next.m_Next.m_Next.m_Next.m_Next.m_Items.f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
};

CMap const &CApp::fp_A(int _n) const { return _n > 0 ? fp_B(_n - 1) : mp_Items; }

// A dereference past the path limit into what holds the followed member: the root is refused for the rule.
void fg_Deep(CLink0 *_pLink)
{
	_pLink->m_pNext->m_pNext->m_pNext->m_pNext->m_pNext->m_pNext->m_Items.f_Clear(); // refused
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
}
// Under the limit: reported (a removal through a holder parameter is a removal of that member).
void fg_Shallow(CLink4 *_pLink) { _pLink->m_pNext->m_pNext->m_Items.f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
