// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=NEW %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OLD %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: old}}" -- -I %S/Inputs


// Assignment 34 item 1 (CONTRACTS.md §2.9 (2), SOLVER.md §9e): DMibReturnsPart, cell by cell, run by BOTH engines with
// every report of each pinned (a T:W / T:C label: what the text says). The old engine's disagreements with the text
// (E-D1 to E-D4, REDESIGN-STATE.md Assignment 34) are built as the old engine has them. Differences between the engines,
// each of a named kind: fg_P_Conv8 and fg_X_MemberIndexed (old only: a null pointer cast and an index 0 the lowering
// normalizes), fg_P_Local3 (new only: a local proven by all its stores, not by the values reaching the return),
// fg_P_Local5 (new only: a local given to a reference-to-const parameter is taken).
// Assignment 34 item 1: DMibReturnsPart (CONTRACTS.md §2.9 (2)) on the old engine, cell by cell. A T:W label: the text
// reports the return; T:C: the text accepts it (P = PLACE class, V = VALUE class, B = both readings).
#include "malterlib-actor-phase.h"
using NMib::NContainer::TCVector;
inline void *operator new(decltype(sizeof 0), void *_p) noexcept { return _p; }
inline int g_Shared = 0;
struct CInner { int m_Value = 0; };
struct CPart
{
	int m_Value = 0;
	int m_Array[4] = {};
	CInner m_Inner;
	mutable int m_Cache = 0;
	int *m_pOther = nullptr;
	int &m_rOther = g_Shared;
	TCVector<int> m_Values;
	union { int m_UInt; float m_UFloat; };
	static int ms_Static;
};
struct CBase { int m_BaseValue = 0; };
struct CDerived : CBase { int m_Own = 0; };
struct CIterator
{
	int &operator * () const;
	int *operator -> () const;
	CIterator &operator ++ ();
	int *m_pAt = nullptr;
	int m_Pos = 0;
};
struct CHolder { CIterator m_It; int *m_p = nullptr; };
int *fg_Plain(CPart *_p);
int *fg_PartOf(DMibReturnsPart() CPart *_p);
int &fg_PartOfRef(DMibReturnsPart() CPart &_r);
int *fg_LoadSlot(DMibReturnsPart() int *const &_Slot);
int &fg_DerefIt(DMibReturnsPart() CIterator const &_It);
CIterator fg_CopyIt(DMibReturnsPart() CIterator const &_It);
CPart *fg_Global();
void fg_Take(CPart *&_p);
void fg_TakeConst(int *const &_p);
using NMib::fg_Move;

// ---- P, parameter form: pointer parameter (CPart *), reference parameter (CPart &) ----
// null
int *fg_P_Null1(DMibReturnsPart() CPart *_p) { return nullptr; } // T:C null
int *fg_P_Null2(DMibReturnsPart() CPart *_p) { return 0; } // T:C null literal 0
int *fg_P_Null3(DMibReturnsPart() CPart *_p) { int *p{}; return p; } // T:C value-initialized local (edge)
int *fg_P_Null4(DMibReturnsPart() CPart *_p) { return (int *)0; } // T:C a null cast
int *fg_P_Null5(DMibReturnsPart() CPart *_p) { return (int *)(long)1; } // T:W not null (edge)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:55: warning: 'fg_P_Null5' is declared to return a part of what it is given (DMibReturnsPart), but what it returns{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:55: warning: 'fg_P_Null5' is declared to return a part of what it is given (DMibReturnsPart), but what it returns{{.*}}
// the root
CPart *fg_P_Root1(DMibReturnsPart() CPart *_p) { return _p; } // T:C
CPart &fg_P_Root2(DMibReturnsPart() CPart &_r) { return _r; } // T:C
CPart *fg_P_Root3(DMibReturnsPart() CPart &_r) { return &_r; } // T:C its address
CPart &fg_P_Root4(DMibReturnsPart() CPart *_p) { return *_p; } // T:C
CPart *fg_P_Root5(DMibReturnsPart() CPart *_p, CPart *_q) { _p = _q; return _p; } // T:W pointed elsewhere
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:77: warning: 'fg_P_Root5' is declared to return a part of what it is given (DMibReturnsPart), but what it returns{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:77: warning: 'fg_P_Root5' is declared to return a part of what it is given (DMibReturnsPart), but what it returns{{.*}}
CPart *fg_P_Root6(DMibReturnsPart() CPart *_p) { _p = _p; return _p; } // T:W pointed again (edge: assigned)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:66: warning: 'fg_P_Root6' is declared to return a part of what it is given (DMibReturnsPart), but what it returns{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:66: warning: 'fg_P_Root6' is declared to return a part of what it is given (DMibReturnsPart), but what it returns{{.*}}
CPart *fg_P_Root7(DMibReturnsPart() CPart *_p) { fg_Take(_p); return _p; } // T:W given where it can be changed
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:70: warning: 'fg_P_Root7' is declared to return a part of what it is given (DMibReturnsPart), but what it returns{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:70: warning: 'fg_P_Root7' is declared to return a part of what it is given (DMibReturnsPart), but what it returns{{.*}}
CPart *fg_P_Root8(DMibReturnsPart() CPart *_p) { CPart **pp = &_p; (void)pp; return _p; } // T:W address taken (edge)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:85: warning: 'fg_P_Root8' is declared to return a part of what it is given (DMibReturnsPart), but what it returns{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:85: warning: 'fg_P_Root8' is declared to return a part of what it is given (DMibReturnsPart), but what it returns{{.*}}
CPart *fg_P_Root9(DMibReturnsPart() CPart *_p) { ++_p; return _p; } // T:W stepped (pointed elsewhere)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:63: warning: 'fg_P_Root9' is declared to return a part of what it is given (DMibReturnsPart), but what it returns{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:63: warning: 'fg_P_Root9' is declared to return a part of what it is given (DMibReturnsPart), but what it returns{{.*}}
CPart *fg_P_Root10(DMibReturnsPart() CPart *_p, CPart *_q) { return _q; } // T:W another parameter
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:69: warning: 'fg_P_Root10' is declared to return a part of what it is given (DMibReturnsPart), but what it return{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:69: warning: 'fg_P_Root10' is declared to return a part of what it is given (DMibReturnsPart), but what it return{{.*}}
CPart *fg_P_Root11(DMibReturnsPart() CPart *_p, CPart *_q) { return _p ? _p : _q; } // T:W one arm another parameter
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:69: warning: 'fg_P_Root11' is declared to return a part of what it is given (DMibReturnsPart), but what it return{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:69: warning: 'fg_P_Root11' is declared to return a part of what it is given (DMibReturnsPart), but what it return{{.*}}
// a part by containment: a member
int *fg_P_Member1(DMibReturnsPart() CPart *_p) { return &_p->m_Value; } // T:C
int &fg_P_Member2(DMibReturnsPart() CPart &_r) { return _r.m_Inner.m_Value; } // T:C nested
int *fg_P_Member3(DMibReturnsPart() CPart *_p) { return &_p->m_Cache; } // T:W mutable
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:57: warning: 'fg_P_Member3' is declared to return a part of what it is given (DMibReturnsPart), but what it retur{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:57: warning: 'fg_P_Member3' is declared to return a part of what it is given (DMibReturnsPart), but what it retur{{.*}}
int *fg_P_Member4(DMibReturnsPart() CPart *_p) { return &_p->m_rOther; } // T:W a reference member's referent
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:57: warning: 'fg_P_Member4' is declared to return a part of what it is given (DMibReturnsPart), but what it retur{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:57: warning: 'fg_P_Member4' is declared to return a part of what it is given (DMibReturnsPart), but what it retur{{.*}}
int *fg_P_Member5(DMibReturnsPart() CPart *_p) { return _p->m_pOther; } // T:W a pointer member's value (what a slot points to)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:57: warning: 'fg_P_Member5' is declared to return a part of what it is given (DMibReturnsPart), but what it retur{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:57: warning: 'fg_P_Member5' is declared to return a part of what it is given (DMibReturnsPart), but what it retur{{.*}}
int **fg_P_Member6(DMibReturnsPart() CPart *_p) { return &_p->m_pOther; } // T:C the pointer member itself (a slot is part)
int *fg_P_Member7(DMibReturnsPart() CPart *_p) { return &_p->m_UInt; } // T:C a union member by containment (edge)
int *fg_P_Member8(DMibReturnsPart() CPart *_p) { return &CPart::ms_Static; } // T:W a static member
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:57: warning: 'fg_P_Member8' is declared to return a part of what it is given (DMibReturnsPart), but what it retur{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:57: warning: 'fg_P_Member8' is declared to return a part of what it is given (DMibReturnsPart), but what it retur{{.*}}
int *fg_P_Member9(DMibReturnsPart() CDerived *_p) { return &_p->m_BaseValue; } // T:C a base's member
CBase *fg_P_Member10(DMibReturnsPart() CDerived *_p) { return _p; } // T:C a base of it
CBase &fg_P_Member11(DMibReturnsPart() CDerived &_r) { return static_cast<CBase &>(_r); } // T:C cast to a base
// an element
int *fg_P_Elem1(DMibReturnsPart() CPart *_p, int _i) { return &_p->m_Array[_i]; } // T:C
int *fg_P_Elem2(DMibReturnsPart() CPart *_p) { return _p->m_Array; } // T:C decayed array
int *fg_P_Elem3(DMibReturnsPart() CPart *_p) { return _p->m_Array + 2; } // T:C stepped by a number
int *fg_P_Elem4(DMibReturnsPart() int *_p) { return &_p[2]; } // T:C p[i] as *(p + i)
int *fg_P_Elem5(DMibReturnsPart() int *_p) { return _p + 1; } // T:C a pointer stepped by a number
int *fg_P_Elem6(DMibReturnsPart() CPart *_p) { return &(_p + 1)->m_Value; } // T:C a pointer parameter stepped: p[i] (edge)
CPart *fg_P_Elem7(DMibReturnsPart() CPart *_p) { return &_p[1]; } // T:C a pointer parameter indexed: p[i] (edge)
CPart *fg_P_Elem8(DMibReturnsPart() CPart &_r) { return &_r + 1; } // T:W a parameter's address stepped
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:57: warning: 'fg_P_Elem8' is declared to return a part of what it is given (DMibReturnsPart), but what it returns{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:57: warning: 'fg_P_Elem8' is declared to return a part of what it is given (DMibReturnsPart), but what it returns{{.*}}
int *fg_P_Elem9(DMibReturnsPart() CPart *_p) { return &1[_p->m_Array]; } // T:C index first (edge)
int *fg_P_Elem10(DMibReturnsPart() int *_p) { return _p - 1; } // T:C stepped back by a number (edge)
// an owned element by a recognised accessor of a declared owner
int &fg_P_Owned1(DMibReturnsPart() CPart &_r) { return _r.m_Values[0]; } // T:C
int &fg_P_Owned2(DMibReturnsPart() TCVector<int> &_v) { return _v[1]; } // T:C
int *fg_P_Owned3(DMibReturnsPart() TCVector<int> &_v) { return begin(_v); } // T:C the free begin declared so
int &fg_P_Owned4(DMibReturnsPart() CPart &_r, TCVector<int> &_o) { return _o[0]; } // T:W another owner
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:75: warning: 'fg_P_Owned4' is declared to return a part of what it is given (DMibReturnsPart), but what it return{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:75: warning: 'fg_P_Owned4' is declared to return a part of what it is given (DMibReturnsPart), but what it return{{.*}}
// the loop variable of a range-for over a part
int *fg_P_Range1(DMibReturnsPart() CPart &_r) { for (int &x : _r.m_Array) return &x; return nullptr; } // T:C
int *fg_P_Range2(DMibReturnsPart() CPart &_r) { for (int x : _r.m_Array) return &x; return nullptr; } // T:W by value: a local (edge)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:81: warning: 'fg_P_Range2' is declared to return a part of what it is given (DMibReturnsPart), but what it return{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:81: warning: 'fg_P_Range2' is declared to return a part of what it is given (DMibReturnsPart), but what it return{{.*}}
int *fg_P_Range3(DMibReturnsPart() TCVector<int> &_v) { for (int &x : _v) return &x; return nullptr; } // T:C over a declared owner
int *fg_P_Range4(DMibReturnsPart() CPart &_r, TCVector<int> &_o) { for (int &x : _o) return &x; return nullptr; } // T:W over another
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:93: warning: 'fg_P_Range4' is declared to return a part of what it is given (DMibReturnsPart), but what it return{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:93: warning: 'fg_P_Range4' is declared to return a part of what it is given (DMibReturnsPart), but what it return{{.*}}
// a callee declared DMibReturnsPart given a part
int *fg_P_Call1(DMibReturnsPart() CPart *_p) { return fg_PartOf(_p); } // T:C
int *fg_P_Call2(DMibReturnsPart() CPart &_r) { return &fg_PartOfRef(_r); } // T:C
int *fg_P_Call3(DMibReturnsPart() CPart *_p) { return fg_Plain(_p); } // T:W undeclared callee
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:55: warning: 'fg_P_Call3' is declared to return a part of what it is given (DMibReturnsPart), but what it returns{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:55: warning: 'fg_P_Call3' is declared to return a part of what it is given (DMibReturnsPart), but what it returns{{.*}}
int *fg_P_Call4(DMibReturnsPart() CPart *_p, CPart *_q) { return fg_PartOf(_q); } // T:W given another
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:66: warning: 'fg_P_Call4' is declared to return a part of what it is given (DMibReturnsPart), but what it returns{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:66: warning: 'fg_P_Call4' is declared to return a part of what it is given (DMibReturnsPart), but what it returns{{.*}}
int *fg_P_Call5(DMibReturnsPart() CPart *_p) { return fg_PartOf(fg_Global()); } // T:W given what isn't a part (edge)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:55: warning: 'fg_P_Call5' is declared to return a part of what it is given (DMibReturnsPart), but what it returns{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:55: warning: 'fg_P_Call5' is declared to return a part of what it is given (DMibReturnsPart), but what it returns{{.*}}
// conditional, comma, parentheses, conversions
int *fg_P_Cond1(DMibReturnsPart() CPart *_p, bool _b) { return _b ? &_p->m_Value : nullptr; } // T:C
int *fg_P_Cond2(DMibReturnsPart() CPart *_p, bool _b) { return _b ? &_p->m_Value : &g_Shared; } // T:W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:64: warning: 'fg_P_Cond2' is declared to return a part of what it is given (DMibReturnsPart), but what it returns{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:64: warning: 'fg_P_Cond2' is declared to return a part of what it is given (DMibReturnsPart), but what it returns{{.*}}
int *fg_P_Comma1(DMibReturnsPart() CPart *_p) { return (g_Shared++, &_p->m_Value); } // T:C
int *fg_P_Comma2(DMibReturnsPart() CPart *_p) { return (&_p->m_Value, &g_Shared); } // T:W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:56: warning: 'fg_P_Comma2' is declared to return a part of what it is given (DMibReturnsPart), but what it return{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:56: warning: 'fg_P_Comma2' is declared to return a part of what it is given (DMibReturnsPart), but what it return{{.*}}
int *fg_P_Paren(DMibReturnsPart() CPart *_p) { return ((&(_p->m_Value))); } // T:C
int const *fg_P_Conv1(DMibReturnsPart() CPart *_p) { return static_cast<int const *>(&_p->m_Value); } // T:C adds const
void *fg_P_Conv2(DMibReturnsPart() CPart *_p) { return &_p->m_Value; } // T:C to void
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:56: warning: 'fg_P_Conv2' is declared to return a part of what it is given (DMibReturnsPart), but what it returns{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:56: warning: 'fg_P_Conv2' is declared to return a part of what it is given (DMibReturnsPart), but what it returns{{.*}}
char *fg_P_Conv3(DMibReturnsPart() CPart *_p) { return reinterpret_cast<char *>(&_p->m_Value); } // T:C other bytes (edge)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:56: warning: 'fg_P_Conv3' is declared to return a part of what it is given (DMibReturnsPart), but what it returns{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:56: warning: 'fg_P_Conv3' is declared to return a part of what it is given (DMibReturnsPart), but what it returns{{.*}}
int *fg_P_Conv4(DMibReturnsPart() CPart const *_p) { return const_cast<int *>(&_p->m_Value); } // T:W removes const
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:61: warning: 'fg_P_Conv4' is declared to return a part of what it is given (DMibReturnsPart), but what it returns{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:61: warning: 'fg_P_Conv4' is declared to return a part of what it is given (DMibReturnsPart), but what it returns{{.*}}
int *fg_P_Conv5(DMibReturnsPart() CPart *_p) { return (int *)(long)&_p->m_Value; } // T:W through an integer
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:55: warning: 'fg_P_Conv5' is declared to return a part of what it is given (DMibReturnsPart), but what it returns{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:55: warning: 'fg_P_Conv5' is declared to return a part of what it is given (DMibReturnsPart), but what it returns{{.*}}
int *fg_P_Conv6(DMibReturnsPart() CPart *_p) { return (int *)&_p->m_Value; } // T:C a C cast keeping the type (edge)
CDerived *fg_P_Conv7(DMibReturnsPart() CBase *_p) { return static_cast<CDerived *>(_p); } // T:C to a derived class (edge)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:60: warning: 'fg_P_Conv7' is declared to return a part of what it is given (DMibReturnsPart), but what it returns{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:60: warning: 'fg_P_Conv7' is declared to return a part of what it is given (DMibReturnsPart), but what it returns{{.*}}
CDerived *fg_P_Conv8(DMibReturnsPart() CBase *_p) { return static_cast<CDerived *>((CBase *)nullptr); } // T:C null cast down (edge)
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:60: warning: 'fg_P_Conv8' is declared to return a part of what it is given (DMibReturnsPart), but what it returns{{.*}}
// locals
int *fg_P_Local1(DMibReturnsPart() CPart *_p) { int *x = &_p->m_Value; return x; } // T:C
int *fg_P_Local2(DMibReturnsPart() CPart *_p, bool _b) { int *x = &_p->m_Value; if (_b) x = &g_Shared; return x; } // T:W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:111: warning: 'fg_P_Local2' is declared to return a part of what it is given (DMibReturnsPart), but what it return{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:111: warning: 'fg_P_Local2' is declared to return a part of what it is given (DMibReturnsPart), but what it return{{.*}}
int *fg_P_Local3(DMibReturnsPart() CPart *_p, bool _b) { int *x = &_p->m_Value; if (_b) return x; x = &g_Shared; return nullptr; } // T:C reaching values (edge)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:96: warning: 'fg_P_Local3' is declared to return a part of what it is given (DMibReturnsPart), but what it return{{.*}}
int *fg_P_Local4(DMibReturnsPart() CPart *_p) { int &x = _p->m_Value; return &x; } // T:C a local reference
int *fg_P_Local5(DMibReturnsPart() CPart *_p) { int *x = &_p->m_Value; fg_TakeConst(x); return x; } // T:C given by reference to const (edge)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:96: warning: 'fg_P_Local5' is declared to return a part of what it is given (DMibReturnsPart), but what it return{{.*}}
int *fg_P_Local6(DMibReturnsPart() CPart *_p) { int *x = &_p->m_Value; int **px = &x; *px = &g_Shared; return x; } // T:W address taken
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:111: warning: 'fg_P_Local6' is declared to return a part of what it is given (DMibReturnsPart), but what it return{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:111: warning: 'fg_P_Local6' is declared to return a part of what it is given (DMibReturnsPart), but what it return{{.*}}
int *fg_P_Local7(DMibReturnsPart() CPart *_p) { int *x = &_p->m_Value; [&] { x = &g_Shared; }(); return x; } // T:W captured by reference
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:105: warning: 'fg_P_Local7' is declared to return a part of what it is given (DMibReturnsPart), but what it return{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:105: warning: 'fg_P_Local7' is declared to return a part of what it is given (DMibReturnsPart), but what it return{{.*}}
int *fg_P_Local8(DMibReturnsPart() CPart *_p) { CPart *q = _p; return &q->m_Value; } // T:C a local copy of the root
int *fg_P_Local9(DMibReturnsPart() CPart *_p) { CPart *q = _p; ++q; return &q->m_Value; } // T:C a local copy of the root stepped: p[i] (edge)
int *fg_P_Local10(DMibReturnsPart() CPart *_p) { int *x = &_p->m_Value; x += 1; return x; } // T:W a local naming a member, stepped (edge)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:88: warning: 'fg_P_Local10' is declared to return a part of what it is given (DMibReturnsPart), but what it retur{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:88: warning: 'fg_P_Local10' is declared to return a part of what it is given (DMibReturnsPart), but what it retur{{.*}}
int *fg_P_Local11(DMibReturnsPart() CPart *_p) { auto *x = &_p->m_Array[0]; ++x; return x; } // T:C an element stepped
// non-proofs
int *fg_P_Not1(DMibReturnsPart() CPart *_p) { return &g_Shared; } // T:W a global
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:54: warning: 'fg_P_Not1' is declared to return a part of what it is given (DMibReturnsPart), but what it returns {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:54: warning: 'fg_P_Not1' is declared to return a part of what it is given (DMibReturnsPart), but what it returns {{.*}}
int *fg_P_Not2(DMibReturnsPart() CPart *_p) { return new int(0); } // T:W heap
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:54: warning: 'fg_P_Not2' is declared to return a part of what it is given (DMibReturnsPart), but what it returns {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:54: warning: 'fg_P_Not2' is declared to return a part of what it is given (DMibReturnsPart), but what it returns {{.*}}
int *fg_P_Not3(DMibReturnsPart() CPart *_p) { static int s; return &s; } // T:W a static local
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:68: warning: 'fg_P_Not3' is declared to return a part of what it is given (DMibReturnsPart), but what it returns {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:68: warning: 'fg_P_Not3' is declared to return a part of what it is given (DMibReturnsPart), but what it returns {{.*}}
int *fg_P_Not4(DMibReturnsPart() CPart *_p) { return [&] { return &_p->m_Value; }(); } // T:W a lambda called in place (edge)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:54: warning: 'fg_P_Not4' is declared to return a part of what it is given (DMibReturnsPart), but what it returns {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:54: warning: 'fg_P_Not4' is declared to return a part of what it is given (DMibReturnsPart), but what it returns {{.*}}
int *fg_P_Not5(DMibReturnsPart() CPart *_p) { return __builtin_addressof(_p->m_Value); } // T:C builtin addressof (edge)
int &&fg_P_Not6(DMibReturnsPart() CPart *_p) { return fg_Move(_p->m_Value); } // T:C a recognised move of a part? (edge)
CPart *fg_P_Not7(DMibReturnsPart() CPart *_p) { return fg_Move(_p); } // T:C an explicit move of the root
CPart *fg_P_Not8(DMibReturnsPart() CPart _v) { return &_v; } // T:W by value: misuse, address of a local
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:55: warning: 'fg_P_Not8' is declared to return a part of what it is given (DMibReturnsPart), but what it returns {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:55: warning: 'fg_P_Not8' is declared to return a part of what it is given (DMibReturnsPart), but what it returns {{.*}}

// ---- V, parameter form: a pointer slot by reference / pointer (VALUE class) ----
int *fg_V_Slot1(DMibReturnsPart() int *const &_Slot) { return _Slot; } // T:C the value it holds
int &fg_V_Slot2(DMibReturnsPart() int *const &_Slot) { return *_Slot; } // T:C what it points to
int *fg_V_Slot3(DMibReturnsPart() int *const *_pSlot) { return *_pSlot; } // T:C through a pointer to the slot
int *fg_V_Slot4(DMibReturnsPart() int *const &_Slot) { return nullptr; } // T:C null
int *fg_V_Slot5(DMibReturnsPart() int *const &_Slot) { return &g_Shared; } // T:W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:63: warning: 'fg_V_Slot5' is declared to return a part of what it is given (DMibReturnsPart), but what it returns{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:63: warning: 'fg_V_Slot5' is declared to return a part of what it is given (DMibReturnsPart), but what it returns{{.*}}
int *fg_V_Slot6(DMibReturnsPart() int *const &_Slot) { return _Slot + 1; } // T:W stepped: not what it holds (edge)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:63: warning: 'fg_V_Slot6' is declared to return a part of what it is given (DMibReturnsPart), but what it returns{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:63: warning: 'fg_V_Slot6' is declared to return a part of what it is given (DMibReturnsPart), but what it returns{{.*}}
int *fg_V_Slot7(DMibReturnsPart() int *const &_Slot) { int *x = _Slot; return x; } // T:C a local holding its value (edge)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:79: warning: 'fg_V_Slot7' is declared to return a part of what it is given (DMibReturnsPart), but what it returns{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:79: warning: 'fg_V_Slot7' is declared to return a part of what it is given (DMibReturnsPart), but what it returns{{.*}}
int *fg_V_Slot8(DMibReturnsPart() int *&_Slot) { return _Slot; } // T:C a non-const slot (edge)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:57: warning: 'fg_V_Slot8' is declared to return a part of what it is given (DMibReturnsPart), but what it returns{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:57: warning: 'fg_V_Slot8' is declared to return a part of what it is given (DMibReturnsPart), but what it returns{{.*}}
int *fg_V_Slot9(DMibReturnsPart() int *const &_Slot, bool _b) { return _b ? _Slot : nullptr; } // T:C conditional (edge)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:72: warning: 'fg_V_Slot9' is declared to return a part of what it is given (DMibReturnsPart), but what it returns{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:72: warning: 'fg_V_Slot9' is declared to return a part of what it is given (DMibReturnsPart), but what it returns{{.*}}
int *fg_V_Slot10(DMibReturnsPart() int *const &_Slot) { return fg_LoadSlot(_Slot); } // T:C nested value-kind call on the root
int *fg_V_Slot11(DMibReturnsPart() CHolder const &_h) { return fg_LoadSlot(_h.m_p); } // T:W nested value-kind call on a part
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:64: warning: 'fg_V_Slot11' is declared to return a part of what it is given (DMibReturnsPart), but what it return{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:64: warning: 'fg_V_Slot11' is declared to return a part of what it is given (DMibReturnsPart), but what it return{{.*}}
CIterator fg_V_It1(DMibReturnsPart() CIterator const &_It) { return _It; } // T:C the root iterator copied
CIterator fg_V_It2(DMibReturnsPart() CIterator _It) { return _It; } // T:C by value, unchanged
CIterator fg_V_It3(DMibReturnsPart() CIterator _It) { ++_It; return _It; } // T:W changed
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:69: warning: 'fg_V_It3' is declared to return a part of what it is given (DMibReturnsPart), but what it returns h{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:69: warning: 'fg_V_It3' is declared to return a part of what it is given (DMibReturnsPart), but what it returns h{{.*}}
CIterator fg_V_It4(DMibReturnsPart() CIterator const &_It) { CIterator x = _It; return x; } // T:C a local copy
CIterator fg_V_It5(DMibReturnsPart() CIterator const &_It, CIterator const &_Other) { return _Other; } // T:W another
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:94: warning: 'fg_V_It5' is declared to return a part of what it is given (DMibReturnsPart), but what it returns h{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:94: warning: 'fg_V_It5' is declared to return a part of what it is given (DMibReturnsPart), but what it returns h{{.*}}
CIterator fg_V_It6(DMibReturnsPart() CIterator const &_It) { return fg_CopyIt(_It); } // T:C nested
CIterator fg_V_It7(DMibReturnsPart() CIterator const &_It) { return fg_Move(const_cast<CIterator &>(_It)); } // T:W const removed (edge)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:69: warning: 'fg_V_It7' is declared to return a part of what it is given (DMibReturnsPart), but what it returns h{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:69: warning: 'fg_V_It7' is declared to return a part of what it is given (DMibReturnsPart), but what it returns h{{.*}}

// ---- B, parameter form: a class slot given back by reference (both readings) ----
int &fg_B_It1(DMibReturnsPart() CIterator const &_It) { return *_It; } // T:C what it points to
int &fg_B_It2(DMibReturnsPart() CIterator const &_It) { return const_cast<int &>(_It.m_Pos); } // T:W const removed
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:64: warning: 'fg_B_It2' is declared to return a part of what it is given (DMibReturnsPart), but what it returns h{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:64: warning: 'fg_B_It2' is declared to return a part of what it is given (DMibReturnsPart), but what it returns h{{.*}}
int const &fg_B_It3(DMibReturnsPart() CIterator const &_It) { return _It.m_Pos; } // T:C a member of it
int &fg_B_It4(DMibReturnsPart() CIterator const &_It) { return g_Shared; } // T:W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:64: warning: 'fg_B_It4' is declared to return a part of what it is given (DMibReturnsPart), but what it returns h{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:64: warning: 'fg_B_It4' is declared to return a part of what it is given (DMibReturnsPart), but what it returns h{{.*}}
int &fg_B_It5(DMibReturnsPart() CIterator const &_It) { return fg_DerefIt(_It); } // T:C nested
int &fg_B_It6(DMibReturnsPart() CHolder const &_h) { return fg_DerefIt(_h.m_It); } // T:W nested value kind on a part (the text's example)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:61: warning: 'fg_B_It6' is declared to return a part of what it is given (DMibReturnsPart), but what it returns h{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:61: warning: 'fg_B_It6' is declared to return a part of what it is given (DMibReturnsPart), but what it returns h{{.*}}
int &fg_B_It7(DMibReturnsPart() CIterator const &_It) { return *_It.m_pAt; } // T:W what a pointer member points to
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:64: warning: 'fg_B_It7' is declared to return a part of what it is given (DMibReturnsPart), but what it returns h{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:64: warning: 'fg_B_It7' is declared to return a part of what it is given (DMibReturnsPart), but what it returns h{{.*}}

// ---- object form ----
struct CObj
{
	DMibReturnsPart() int *f_O1() { return &m_Value; } // T:C
	DMibReturnsPart() CObj *f_O2() { return this; } // T:C
	DMibReturnsPart() CObj &f_O3() { return *this; } // T:C
	DMibReturnsPart() int *f_O4() { return nullptr; } // T:C
	DMibReturnsPart() int *f_O5() { return &g_Shared; } // T:W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:41: warning: 'f_O5' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:41: warning: 'f_O5' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here {{.*}}
	DMibReturnsPart() CObj *f_O6() { return this + 1; } // T:W this stepped
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:42: warning: 'f_O6' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:42: warning: 'f_O6' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here {{.*}}
	DMibReturnsPart() CObj *f_O7() { return &this[1]; } // T:W this indexed
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:42: warning: 'f_O7' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:42: warning: 'f_O7' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here {{.*}}
	DMibReturnsPart() int *f_O8() { return m_pOther; } // T:W a pointer member's value
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:41: warning: 'f_O8' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:41: warning: 'f_O8' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here {{.*}}
	DMibReturnsPart() int *f_O9() { return &m_Cache; } // T:W mutable
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:41: warning: 'f_O9' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:41: warning: 'f_O9' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here {{.*}}
	DMibReturnsPart() int *f_O10(int _i) { return &m_Array[_i]; } // T:C
	DMibReturnsPart() int &f_O11() { return m_Values[0]; } // T:C an owned element
	DMibReturnsPart() int *f_O12() { CObj *p = this; return &p->m_Value; } // T:C a local made from this
	DMibReturnsPart() int *f_O13() { CObj *p = this; ++p; return &p->m_Value; } // T:W stepped local
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:63: warning: 'f_O13' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:63: warning: 'f_O13' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here{{.*}}
	DMibReturnsPart() int *f_O14(CObj &_Other) { return &_Other.m_Value; } // T:W another object
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:54: warning: 'f_O14' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:54: warning: 'f_O14' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here{{.*}}
	DMibReturnsPart() int *f_O15() { return f_O1(); } // T:C nested on this
	DMibReturnsPart() int *f_O16(CObj &_Other) { return _Other.f_O1(); } // T:W nested on another
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:54: warning: 'f_O16' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:54: warning: 'f_O16' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here{{.*}}
	DMibReturnsPart() int *f_O17() { return &m_Inner.m_Value; } // T:C
	DMibReturnsPart() int const *f_O18() const { return &m_Value; } // T:C const member function
	DMibReturnsPart() int *f_O19() const { return const_cast<int *>(&m_Value); } // T:W const removed
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:48: warning: 'f_O19' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:48: warning: 'f_O19' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here{{.*}}
	DMibReturnsPart() int *f_O20() { return &(*this).m_Value; } // T:C
	DMibReturnsPart() int *f_O21() { return m_Array; } // T:C decayed
	DMibReturnsPart() int *f_O22() { CObj &r = *this; return &r.m_Value; } // T:C a local reference to the object
	DMibReturnsPart() int *f_O23(bool _b) { return _b ? &m_Value : &m_Array[0]; } // T:C conditional of parts
	DMibReturnsPart() int *f_O24() { return [this] { return &m_Value; }(); } // T:W a lambda called in place (edge)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:42: warning: 'f_O24' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:42: warning: 'f_O24' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here{{.*}}
	int m_Value = 0;
	int m_Array[4] = {};
	CInner m_Inner;
	mutable int m_Cache = 0;
	int *m_pOther = nullptr;
	TCVector<int> m_Values;
};
struct CObjExplicit
{
	DMibReturnsPart() int *f_E1(this CObjExplicit &Self) { return &Self.m_Value; } // T:C the explicit object
	DMibReturnsPart() int *f_E2(this CObjExplicit &Self, CObjExplicit &_Other) { return &_Other.m_Value; } // T:W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:86: warning: 'f_E2' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:86: warning: 'f_E2' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here {{.*}}
	int m_Value = 0;
};
struct CDerivedObj : CObj
{
	DMibReturnsPart() int *f_D1() { return &m_Value; } // T:C an inherited member
	DMibReturnsPart() CObj *f_D2() { return this; } // T:C this as its base
	DMibReturnsPart() int *f_D3() { return &static_cast<CObj *>(this)->m_Value; } // T:C a written cast to the base
	DMibReturnsPart() int *f_D4() const { return const_cast<int *>(&static_cast<CObj const *>(this)->m_Value); } // T:W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:47: warning: 'f_D4' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:47: warning: 'f_D4' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here {{.*}}
};
// object form of both readings: a slot class giving what it holds by value
struct CItObj
{
	int &operator * () const;
	DMibReturnsPart() int &f_Pos() { return m_Pos; } // T:C a member it holds by value
	DMibReturnsPart() int &f_At() { return *m_pAt; } // T:W what it points to: never a part
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:41: warning: 'f_At' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:41: warning: 'f_At' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here {{.*}}
	int m_Pos = 0;
	int *m_pAt = nullptr;
};

// ---- member form ----
struct CNamed
{
	DMibReturnsPart(m_Part) int *f_M1() { return &m_Part.m_Value; } // T:C a part of the member
	DMibReturnsPart(m_Part) CPart &f_M2() { return m_Part; } // T:C the member itself
	DMibReturnsPart(m_Part) CPart *f_M3() { return &this->m_Part; } // T:C
	DMibReturnsPart(m_Part) int *f_M4() { return &m_Other; } // T:W another member
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:47: warning: 'f_M4' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:47: warning: 'f_M4' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here {{.*}}
	DMibReturnsPart(m_Part) CNamed *f_M5() { return this; } // T:W the object as a whole
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:50: warning: 'f_M5' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:50: warning: 'f_M5' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here {{.*}}
	DMibReturnsPart(m_Part) int *f_M6() { return nullptr; } // T:C
	DMibReturnsPart(m_Part) int *f_M7(CNamed &_Other) { return &_Other.m_Part.m_Value; } // T:W another object's member
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:61: warning: 'f_M7' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:61: warning: 'f_M7' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here {{.*}}
	DMibReturnsPart(m_Part) int *f_M8() { CNamed *p = this; return &p->m_Part.m_Value; } // T:C a local pointer from this
	DMibReturnsPart(m_Part) int *f_M9() { CPart &r = m_Part; return &r.m_Value; } // T:C a local reference to the member
	DMibReturnsPart(m_Part) int *f_M10() { CNamed *p = this; ++p; return &p->m_Part.m_Value; } // T:W stepped
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:71: warning: 'f_M10' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:71: warning: 'f_M10' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here{{.*}}
	DMibReturnsPart(m_Part) int *f_M11() { return m_Part.m_pOther; } // T:W what a pointer member points to
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:48: warning: 'f_M11' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:48: warning: 'f_M11' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here{{.*}}
	DMibReturnsPart(m_Part) int &f_M12() { return m_Part.m_Values[0]; } // T:C an owned element
	DMibReturnsPart(m_Values) int &f_M13() { return m_Values[0]; } // T:C an element of the member, an owner
	DMibReturnsPart(m_Values) int *f_M14() { for (int &x : m_Values) return &x; return nullptr; } // T:C range over it
	DMibReturnsPart(m_Part) int *f_M15() { return fg_PartOf(&m_Part); } // T:C nested given the member
	DMibReturnsPart(m_Part) int *f_M16() { return fg_PartOf(&m_Spare); } // T:W nested given another member
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:48: warning: 'f_M16' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:48: warning: 'f_M16' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here{{.*}}
	DMibReturnsPart(m_Part) int *f_M17(bool _b) { return _b ? &m_Part.m_Value : &m_Part.m_Array[1]; } // T:C
	DMibReturnsPart(m_Part) int *f_M18() { return &(this + 1)->m_Part.m_Value; } // T:W this stepped
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:48: warning: 'f_M18' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:48: warning: 'f_M18' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here{{.*}}
	DMibReturnsPart(m_It) int &f_M19() { return *m_It; } // T:C a class slot member, what it points to (both)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:46: warning: 'f_M19' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:46: warning: 'f_M19' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here{{.*}}
	DMibReturnsPart(m_It) int &f_M20() { return m_It.m_Pos; } // T:C a member of the slot (both)
	CPart m_Part;
	CPart m_Spare;
	int m_Other = 0;
	TCVector<int> m_Values;
	CIterator m_It;
};
struct CNamedDerived : CNamed
{
	DMibReturnsPart(m_Part) int *f_N1() { return &m_Part.m_Value; } // T:C an inherited Member
	DMibReturnsPart(m_Part) int *f_N2() { return &static_cast<CNamed *>(this)->m_Part.m_Value; } // T:C a cast to the base
	DMibReturnsPart(m_Part) int *f_N3() { CNamed &r = *this; return &r.m_Part.m_Value; } // T:C a local reference made once
	DMibReturnsPart(m_Part) int *f_N4() { CNamed *p = this; p = nullptr; return &p->m_Part.m_Value; } // T:W re-pointed local
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:78: warning: 'f_N4' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:78: warning: 'f_N4' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here {{.*}}
};
// added after the first run
CBase *fg_X_ToBase(DMibReturnsPart() CDerived *_p) { return static_cast<CBase *>(_p); } // T:C a written cast to a base
int const *fg_X_CConst(DMibReturnsPart() CPart *_p) { return (int const *)&_p->m_Value; } // T:C a C cast adding const
int *fg_X_MemberStepped(DMibReturnsPart() CPart *_p) { return &_p->m_Value + 1; } // T:W a member's address stepped
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:63: warning: 'fg_X_MemberStepped' is declared to return a part of what it is given (DMibReturnsPart), but what it{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:63: warning: 'fg_X_MemberStepped' is declared to return a part of what it is given (DMibReturnsPart), but what it{{.*}}
int *fg_X_MemberIndexed(DMibReturnsPart() CPart *_p) { return &(&_p->m_Value)[0]; } // T:W a member's address indexed (edge)
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:63: warning: 'fg_X_MemberIndexed' is declared to return a part of what it is given (DMibReturnsPart), but what it{{.*}}
CPart *fg_X_MoveRoot(DMibReturnsPart() CPart *_p) { return fg_Move(_p); } // T:C an explicit move of the root
CIterator fg_X_MoveIt(DMibReturnsPart() CIterator _It) { return fg_Move(_It); } // T:C an explicit move of the root iterator
int *fg_X_Ternary3(DMibReturnsPart() CPart *_p, int _i) { return _i == 0 ? &_p->m_Value : _i == 1 ? &_p->m_Array[1] : nullptr; } // T:C
int *fg_X_LocalCond(DMibReturnsPart() CPart *_p, bool _b) { int *x = _b ? &_p->m_Value : nullptr; return x; } // T:C
int *fg_X_LocalGiven(DMibReturnsPart() CPart *_p) { int *x = &_p->m_Value; int *&rx = x; rx = &g_Shared; return x; } // T:W a reference alias
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:113: warning: 'fg_X_LocalGiven' is declared to return a part of what it is given (DMibReturnsPart), but what it re{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:113: warning: 'fg_X_LocalGiven' is declared to return a part of what it is given (DMibReturnsPart), but what it re{{.*}}
int *fg_X_LocalTwo(DMibReturnsPart() CPart *_p) { int *x = &_p->m_Value; int *y = x; return y; } // T:C a local from a local
int *fg_X_Static(DMibReturnsPart() CPart *_p) { static int *s = &g_Shared; return s; } // T:W a static local's value
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:83: warning: 'fg_X_Static' is declared to return a part of what it is given (DMibReturnsPart), but what it return{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:83: warning: 'fg_X_Static' is declared to return a part of what it is given (DMibReturnsPart), but what it return{{.*}}
int *fg_X_Param2(DMibReturnsPart() CPart *_p, DMibReturnsPart() CPart *_q) { return &_p->m_Value; } // T:W two roots: only what all have (edge)
int *fg_X_Param2b(DMibReturnsPart() CPart *_p, DMibReturnsPart() CPart *_q) { return nullptr; } // T:C two roots, null
int *fg_X_OwnedIt(DMibReturnsPart() NMib::NContainer::TCMap<int, int> &_m) { return _m.f_FindEqual(1); } // T:W a key of the element's type can give it back
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:85: warning: 'fg_X_OwnedIt' is declared to return a part of what it is given (DMibReturnsPart), but what it retur{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:85: warning: 'fg_X_OwnedIt' is declared to return a part of what it is given (DMibReturnsPart), but what it retur{{.*}}
CInner *fg_X_OwnedIt2(DMibReturnsPart() NMib::NContainer::TCMap<char, CInner> &_m, char _k) { return _m.f_FindEqual(_k); } // T:C a lookup by a plain key
CInner *fg_X_OwnedIt3(DMibReturnsPart() NMib::NContainer::TCMap<char, CInner> &_m, NMib::NContainer::TCMap<char, CInner> &_o, char _k) { return _o.f_FindEqual(_k); } // T:W another owner
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:145: warning: 'fg_X_OwnedIt3' is declared to return a part of what it is given (DMibReturnsPart), but what it retu{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:145: warning: 'fg_X_OwnedIt3' is declared to return a part of what it is given (DMibReturnsPart), but what it retu{{.*}}
CPart *fg_X_Captured(DMibReturnsPart() CPart *_p, CPart *_q) { [&] { _p = _q; }(); return _p; } // T:W the root changed in a lambda
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:91: warning: 'fg_X_Captured' is declared to return a part of what it is given (DMibReturnsPart), but what it retu{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:91: warning: 'fg_X_Captured' is declared to return a part of what it is given (DMibReturnsPart), but what it retu{{.*}}
CPart *fg_X_CapturedLater(DMibReturnsPart() CPart *_p, CPart *_q) { auto f = [&] { _p = _q; }; f(); return _p; } // T:W changed by a closure called later
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:108: warning: 'fg_X_CapturedLater' is declared to return a part of what it is given (DMibReturnsPart), but what it{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:108: warning: 'fg_X_CapturedLater' is declared to return a part of what it is given (DMibReturnsPart), but what it{{.*}}
CPart *fg_X_PlacementNew(DMibReturnsPart() CPart *_p, CPart *_q) { new (&_p) CPart *(_q); return _p; } // T:W rebuilt by placement new
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:98: warning: 'fg_X_PlacementNew' is declared to return a part of what it is given (DMibReturnsPart), but what it {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:98: warning: 'fg_X_PlacementNew' is declared to return a part of what it is given (DMibReturnsPart), but what it {{.*}}
CPart *fg_X_Memcpy(DMibReturnsPart() CPart *_p, CPart *_q) { __builtin_memcpy(&_p, &_q, sizeof _p); return _p; } // T:W written by memcpy
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:108: warning: 'fg_X_Memcpy' is declared to return a part of what it is given (DMibReturnsPart), but what it return{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:108: warning: 'fg_X_Memcpy' is declared to return a part of what it is given (DMibReturnsPart), but what it return{{.*}}
int *fg_X_Union(DMibReturnsPart() CPart *_p) { union { int *a; long b; } u; u.a = &_p->m_Value; u.b += 4; return u.a; } // T:W a union pun
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:114: warning: 'fg_X_Union' is declared to return a part of what it is given (DMibReturnsPart), but what it returns{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:114: warning: 'fg_X_Union' is declared to return a part of what it is given (DMibReturnsPart), but what it returns{{.*}}
int &fg_X_OwnedDeref(DMibReturnsPart() NMib::NContainer::TCMap<int, int> &_m) { return *_m.f_GetIterator(); } // T:C * of its iterator
struct CExplicitParameter
{
	int *f_Q1(DMibReturnsPart() this CExplicitParameter &Self) { return &Self.m_Value; } // T:C the explicit object declared so as a parameter
	int *f_Q2(DMibReturnsPart() this CExplicitParameter &Self, CPart &_o) { return &_o.m_Value; } // T:W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:81: warning: 'f_Q2' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:81: warning: 'f_Q2' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here {{.*}}
	int m_Value = 0;
};
int fg_X_Scalar(DMibReturnsPart() int const &_r) { return _r; } // T:C a result that can't refer (a misuse) returning the root's value
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:46: warning: '_r' is declared to be what 'fg_X_Scalar' returns a part of (DMibReturnsPart), but 'fg_X_Scalar' ret{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:46: warning: '_r' is declared to be what 'fg_X_Scalar' returns a part of (DMibReturnsPart), but 'fg_X_Scalar' ret{{.*}}
template <typename T> T *fg_T_Generic(DMibReturnsPart() T *_p) { return _p; } // T:C instantiated below
template <typename T> int *fg_T_Global(DMibReturnsPart() T *_p) { return &g_Shared; } // T:W instantiated below
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:74: warning: 'fg_T_Global' is declared to return a part of what it is given (DMibReturnsPart), but what it return{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:74: warning: 'fg_T_Global' is declared to return a part of what it is given (DMibReturnsPart), but what it return{{.*}}
inline void fg_Instantiate(CPart *p) { fg_T_Generic(p); fg_T_Global(p); }
