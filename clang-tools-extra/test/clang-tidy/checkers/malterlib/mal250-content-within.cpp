// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: false}}" -- -fblocks -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=,ON %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -fblocks -I %S/Inputs

// The words of a class whose objects hold what they are given: DMibKeepsContentWithin, each member function's own body; DMibEndRunsContent, the destructor's; DMibTellsContentHeld, what puts something into the object; and the function that makes one of what it is given (DMibResultHoldsCopyOfArgument). W: reported; C: clean.
#include "malterlib-scope-guard.h"
#include "malterlib-runs-in-place.h"
#define WITHIN DMibKeepsContentWithin
#define RUNS DMibEndRunsContent
#define HELD DMibTellsContentHeld
#define COPY DMibResultHoldsCopyOfArgument
using NMib::fg_Move; using NMib::fg_Forward;
struct CF { CF(); CF(CF &&); CF(CF const &); CF &operator = (CF &&); CF &operator = (CF const &); ~CF(); void operator () (); void operator () (int _n); void f_Undeclared(); void f_ToConst() const; [[clang::annotate("malterlib-replaces-held-value")]] void f_Reset(); void *m_p; };
extern CF *g_pF; extern CF g_F; extern void *g_pV; extern int g_n; extern bool g_b; void fg_Any(CF &_f); void fg_AnyV(void *_p); void fg_Take(CF _f); void fg_Num(int _n); void fg_Text(char const *_p); CF fg_Other(); struct COther { CF m_f; }; extern COther g_Other; struct CF2 { CF2(); template <typename F> CF2(F &&_f); void operator () (); void *m_p; };
// What the bodies do with what is held.
struct WITHIN A1 {
	A1(CF &&_f) : m_f(fg_Move(_f)) {} // C
	A1(CF const &_f) : m_f(_f) {} // C a copy
	A1(CF &_f, int) : m_f(_f) { g_pF = &_f; } // W the argument, by its address
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'A1' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'A1' that, or an address of the object, is kept here in 'g_pF', which never ends; keep it in the object, or only run it there
	A1(CF &&_f, char) : m_f(fg_Move(_f)) { g_F = m_f; } // W a copy in a global
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'A1' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'A1' that, or an address of the object, is given here to parameter 1 of 'operator=', which doesn't declare s{{.*}}
	A1(CF &&_f, short) : m_f(fg_Other()) { fg_Any(_f); } // W the argument, to what declares nothing
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'A1' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'A1' that, or an address of the object, is given here to parameter 1 of 'fg_Any', which doesn't declare so; {{.*}}
	A1(CF &&_f, long) : A1(fg_Move(_f)) {} // C another constructor of the class
	A1(void *_p) : m_f(fg_Other()) { g_pV = this; } // W the object's address
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'A1' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'A1' that, or an address of the object, is put here where it isn't followed; keep it in the object, or only run it there
	A1(A1 &&_o) : m_f(fg_Move(_o.m_f)) { _o.m_n = 0; } // C
	A1(A1 const &_o) : m_f(_o.m_f) { g_pF = const_cast<CF *>(&_o.m_f); } // W const taken away; W the other's
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'A1' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'A1' that, or an address of the object, is put here where it isn't followed; keep it in the object, or only run it there
// CHECK-MESSAGES-ON: :[[@LINE-2]]:42: warning: '_o' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be read after the call, given to a parameter declared {{.*}}
	A1 &operator = (A1 &&_o) { m_f = fg_Move(_o.m_f); return *this; } // C
	A1 &operator = (A1 const &_o) { if (this != &_o) m_f = _o.m_f; g_n = _o.m_n; return *this; } // C
	~A1() { fg_Any(m_f); } // W the destructor too
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'A1' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in '~A1' that, or an address of the object, is given here to parameter 1 of 'fg_Any', which doesn't declare so;{{.*}}
	void f01() { m_f(); } // C run
	void f02() { m_n = 1; g_n = m_n; fg_Num(m_n); fg_Text("x"); } // C numbers
	bool f03() const { return m_n != 0; } // C
	int f04() const { return m_n; } // C
	CF &f05() { return m_f; } // W given by its result
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'A1' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'f05' that, or an address of the object, is returned here; keep it in the object, or only run it there
	CF f06() { return m_f; } // W a copy
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'A1' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'f06' that, or an address of the object, is held here by what is returned; keep it in the object, or only run it there
	CF f07() { return fg_Move(m_f); } // W moved
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'A1' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'f07' that, or an address of the object, is held here by what is returned; keep it in the object, or only run it there
	CF *f08() { return &m_f; } // W its address
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'A1' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'f08' that, or an address of the object, is returned here; keep it in the object, or only run it there
	A1 &f09() { return *this; } // C the object: who calls it has that
	A1 *f10() { return this; } // C
	A1 f11() { return *this; } // W a copy of the object, to anyone
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'A1' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'f11' that, or an address of the object, is held here by what is returned; keep it in the object, or only run it there
	void f12() { g_pF = &m_f; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'A1' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'f12' that, or an address of the object, is kept here in 'g_pF', which never ends; keep it in the object, or only run it there
	void f13() { g_F = m_f; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'A1' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'f13' that, or an address of the object, is given here to parameter 1 of 'operator=', which doesn't declare {{.*}}
	void f14() { g_Other.m_f = fg_Move(m_f); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'A1' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'f14' that, or an address of the object, is given here to parameter 1 of 'operator=', which doesn't declare {{.*}}
	void f15() { fg_Any(m_f); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'A1' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'f15' that, or an address of the object, is given here to parameter 1 of 'fg_Any', which doesn't declare so;{{.*}}
	void f16() { fg_Take(m_f); } // W by value
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'A1' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'f16' that, or an address of the object, is put here where it isn't followed; keep it in the object, or only run it there
	void f17() { fg_AnyV(this); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'A1' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'f17' that, or an address of the object, is put here where it isn't followed; keep it in the object, or only run it there
	void f18() { m_f.f_Undeclared(); } // W its own function that declares nothing
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'A1' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'f18' that, or an address of the object, is given here as the object of 'f_Undeclared', which doesn't declar{{.*}}
	void f19() { m_f.f_ToConst(); } // W to const says nothing
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'A1' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'f19' that, or an address of the object, is given here as the object of 'f_ToConst', which doesn't declare w{{.*}}
	void f20() { m_f.f_Reset(); } // C declared to replace what it holds
	void f21() { f01(); this->f12(); } // C member functions of the class, each asked itself
	void f22(CF &o_f) { o_f = m_f; } // W out by a parameter
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'A1' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'f22' that, or an address of the object, is given here to parameter 1 of 'operator=', which doesn't declare {{.*}}
	void f23(CF &o_f) { m_f = fg_Move(o_f); } // C in
	void f24(CF *_p) { g_pF = _p; } // C nothing of the object
	void f25() { auto f = [this] { m_f(); }; f(); } // W a closure isn't followed
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'A1' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'f25' that, or an address of the object, is put here where it isn't followed; keep it in the object, or only run it there
	void f26() { auto f = [f = m_f]() mutable { f(); }; fg_Any(*(CF *)&f); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'A1' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'f26' that, or an address of the object, is put here where it isn't followed; keep it in the object, or only run it there
// CHECK-MESSAGES: :[[@LINE-2]]:29: warning: 'A1' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'f26' that, or an address of the object, is put here where it isn't followed; keep it in the object, or only run it there
// CHECK-MESSAGES: :[[@LINE-3]]:61: warning: 'A1' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'f26' that, or an address of the object, is given here to parameter 1 of 'fg_Any', which doesn't declare so;{{.*}}
// CHECK-MESSAGES: :[[@LINE-4]]:62: warning: 'A1' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'f26' that, or an address of the object, is put here where it isn't followed; keep it in the object, or only run it there
	void f27() { CF f(m_f); f(); } // W a local that isn't followed: its end can hand it on
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'A1' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'f27' that, or an address of the object, is put here where it isn't followed; keep it in the object, or only run it there
// CHECK-MESSAGES: :[[@LINE-2]]:26: warning: 'A1' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'f27' that, or an address of the object, is given here as the object of 'operator()', which doesn't declare {{.*}}
	void f28() { throw m_f; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'A1' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'f28' that, or an address of the object, is thrown here; keep it in the object, or only run it there
	void f29() { new CF(m_f); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'A1' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'f29' that, or an address of the object, is kept here in another object; keep it in the object, or only run it there
	void f30() { static CF s = m_f; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'A1' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'f30' that, or an address of the object, is kept here in 's', which never ends; keep it in the object, or only run it there
	void f31() { m_pNext = this; } // C its own address in the object
	void f32() { m_pNext->m_f = m_f; } // W through a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'A1' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'f32' that, or an address of the object, is given here as the object of 'operator=', which doesn't declare w{{.*}}
	void f33() { m_Array[1] = m_f; m_Array[0](); } // C
	void f34(int _i) { m_Array[_i](); } // C
	void f35(A1 &o_a) { o_a = *this; } // W into an object that is given
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'A1' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'f35' that, or an address of the object, is given here to parameter 1 of 'operator=', which doesn't declare {{.*}}
	template <typename ...P> void f36(P &&...p) { m_f(fg_Forward<P>(p)...); }
	static void fs_37(A1 &_a) { g_pF = &_a.m_f; } // C no member function of an object: what calls it gives the object on
	friend void fg_Friend(A1 &_a);
	void f38() { fg_Friend(*this); } // W to a friend
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'A1' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'f38' that, or an address of the object, is given here to parameter 1 of 'fg_Friend', which doesn't declare {{.*}}
	void f39() { g_n = int(long(this)); } // W as a number
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'A1' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'f39' that, or an address of the object, is put here where it isn't followed; keep it in the object, or only run it there
	void f40() { __builtin_memcpy(&g_F, &m_f, sizeof(m_f)); } // W its bytes
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'A1' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'f40' that, or an address of the object, is put here where it isn't followed; keep it in the object, or only run it there
	void f41() { m_f2(); if (m_pf) m_pf(); } // C run: by a pointer
	void f42() { g_pV = (void *)m_pf; } // W the pointer
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'A1' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'f42' that, or an address of the object, is put here where it isn't followed; keep it in the object, or only run it there
	virtual void f43() { m_f(); } // C
	[[clang::annotate("malterlib-unverified")]] void f44() { g_pF = &m_f; } // C taken as given
	int f45() { return m_n = 3; } // C
	CF *f46(CF *_p) { return _p; } // C what it was given
	CF m_f; CF2 m_f2; void (*m_pf)(); int m_n; A1 *m_pNext; CF m_Array[3];
};
void fg_Friend(A1 &_a) { g_pF = &_a.m_f; } // C who gives it the object is reported
void fg_UseA(A1 &_a) { _a.f36(1); }
struct WITHIN A2 { A2(CF &&_f); void f_X(); CF m_f; }; A2::A2(CF &&_f) : m_f(fg_Move(_f)) {} void A2::f_X() { g_pF = &m_f; } // W defined outside
// CHECK-MESSAGES: :[[@LINE-1]]:118: warning: 'A2' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'f_X' that, or an address of the object, is kept here in 'g_pF', which never ends; keep it in the object, or only run it there
struct CBaseNo { CBaseNo(CF &&_f); void f_Base(); CF m_f; }; struct WITHIN A3 : CBaseNo {
	A3(CF &&_f) : CBaseNo(fg_Move(_f)) {} // W to a base that declares nothing
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'A3' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'A3' that, or an address of the object, is given here to parameter 1 of 'CBaseNo', which doesn't declare so;{{.*}}
	void f_X() { f_Base(); } // W a function of the base
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'A3' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'f_X' that, or an address of the object, is given here as the object of 'f_Base', which doesn't declare what{{.*}}
	void f_Y() { m_f(); } }; // C
struct WITHIN CBaseYes { CBaseYes(CF &&_f) : m_f(fg_Move(_f)) {} void f_Base() { m_f(); } CF m_f; }; struct WITHIN A4 : CBaseYes { A4(CF &&_f) : CBaseYes(fg_Move(_f)) {} }; // C
struct A5 : CBaseYes { using CBaseYes::CBaseYes; CF *f_Take() { return &m_f; } }; // C a class derived from it, without the word: nothing is said of it
template <typename F> struct WITHIN TCA { TCA(F &&_f) : m_f(fg_Move(_f)) {} F &f_Get() { return m_f; } F m_f; }; void fg_UseT(CF &_f) { TCA<CF> t(fg_Move(_f)); t.f_Get(); } // W in its template, where it is instantiated
// CHECK-MESSAGES: :[[@LINE-1]]:97: warning: 'TCA<CF>' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'f_Get' that, or an address of the object, is returned here; keep it in the object, or only run it there
template <typename F> struct WITHIN TCNever { F &f_Get() { return m_f; } F m_f; }; // C never
// What a constructor or an assignment is given goes on through what is called on the object: that is held to its object alone.
extern long g_l; extern void **g_ppV; template <typename F> struct TCSaysNothing { F m_f; void operator () (); }; template <typename F> struct WITHIN RUNS TCInner { TCInner(F &&_f) : m_h{fg_Move(_f)} {} ~TCInner() { m_h(); } TCSaysNothing<F> m_h; }; template <typename F> struct WITHIN RUNS TCRight { TCRight(F &&_f) : m_f(fg_Move(_f)) {} ~TCRight() { m_f(); } F m_f; };
struct CTakes { void operator () (CF &_f); [[clang::annotate("malterlib-replaces-held-value")]] void f_Reset(CF &_f); int m_n; };
struct WITHIN A6 { CF m_f; CTakes m_Takes; void (*m_pf)(CF &);
	void f_S(CF &_f) { g_pF = &_f; } void f_C(CF const &_f) const; virtual void f_V(CF &_f); template <typename T> void f_T(T &_t) { g_pV = &_t; } void operator += (CF &_f); void operator () (CF &_f); void operator = (CF &&_f) { m_f = fg_Move(_f); } bool f_Is() const { return true; } int f_N(int _n) const; // C what isn't of the object is asked where it is given
	A6(CF &&_f, int (*)[1]) : m_f(fg_Move(_f)) { f_S(_f); } // W to a function of the class
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'A6' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'A6' that, or an address of the object, is given here to parameter 1 of 'f_S', which doesn't declare so; kee{{.*}}
	A6(CF &&_f, int (*)[2]) : m_f(fg_Move(_f)) { f_C(_f); } // W to a const one
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'A6' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'A6' that, or an address of the object, is given here to parameter 1 of 'f_C', which doesn't declare so; kee{{.*}}
	A6(CF &&_f, int (*)[3]) : m_f(fg_Move(_f)) { f_V(_f); } // W a virtual one
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'A6' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'A6' that, or an address of the object, is given here to parameter 1 of 'f_V', which doesn't declare so; kee{{.*}}
	A6(CF &&_f, int (*)[4]) : m_f(fg_Move(_f)) { f_T(_f); } // W a template
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'A6' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'A6' that, or an address of the object, is given here to parameter 1 of 'f_T', which doesn't declare so; kee{{.*}}
	A6(CF &&_f, int (*)[5]) : m_f(fg_Move(_f)) { *this += _f; } // W an operator
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 'A6' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'A6' that, or an address of the object, is given here to parameter 1 of 'operator+=', which doesn't declare {{.*}}
	A6(CF &&_f, int (*)[6]) : m_f(fg_Move(_f)) { (*this)(_f); } // W the call operator
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'A6' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'A6' that, or an address of the object, is given here to parameter 1 of 'operator()', which doesn't declare {{.*}}
	A6(CF &&_f, int (*)[7]) : m_f(fg_Move(_f)) { m_Takes(_f); } // W a member that is run
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'A6' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'A6' that, or an address of the object, is given here to parameter 1 of 'operator()', which doesn't declare {{.*}}
	A6(CF &&_f, int (*)[8]) : m_f(fg_Move(_f)) { m_Takes.f_Reset(_f); } // W a member's function that replaces what it holds
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: 'A6' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'A6' that, or an address of the object, is given here to parameter 1 of 'f_Reset', which doesn't declare so;{{.*}}
	A6(CF &&_f, int (*)[9]) : m_f(fg_Move(_f)) { m_pf(_f); } // W a pointer to a function
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'A6' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'A6' that, or an address of the object, is given here to what isn't told; keep it in the object, or only run it there
	A6(CF &&_f, int (*)[10]) : m_f((f_S(_f), fg_Move(_f))) {} // W before it is moved
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'A6' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'A6' that, or an address of the object, is given here to parameter 1 of 'f_S', which doesn't declare so; kee{{.*}}
	A6(CF &&_f, int (*)[11]) : m_f(_f) { *this = fg_Move(_f); } // C an assignment is held to what it is given
	A6(CF &&_f, int (*)[12]) : m_f(fg_Move(_f)) { f_N(3); if (f_Is()) m_f(5); } // C numbers
	A6 &operator = (A6 &&_o) { f_T(_o); return *this; } // W what the assignment is given
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'A6' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'operator=' that, or an address of the object, is given here to parameter 1 of 'f_T', which doesn't declare {{.*}}
	void f_X() { if (f_Is() && f_N(1)) m_f(); } // C const functions of the class
	void f_Y() const { if (f_Is()) g_n = f_N(1); } // C from a const one
	void f_Z() { f_T(m_f); } }; // W what the object holds
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'A6' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'f_Z' that, or an address of the object, is given here to parameter 1 of 'f_T', which doesn't declare so; ke{{.*}}
// What a function of a base is called on is the object, whatever its name is.
struct CRuns { void operator () (); [[clang::annotate("malterlib-replaces-held-value")]] void f_Reset(); void f_Run(); }; struct WITHIN RUNS CRunsHeld { ~CRunsHeld() { m_f(); } void operator () () { m_f(); } CF m_f; };
struct WITHIN A9 : CRuns { CF m_f; CRuns m_Member;
	void f1() { CRuns::operator () (); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'A9' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'f1' that, or an address of the object, is given here as the object of 'operator()', which doesn't declare w{{.*}}
	void f2() { f_Reset(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'A9' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'f2' that, or an address of the object, is given here as the object of 'f_Reset', which doesn't declare what{{.*}}
	void f3() { f_Run(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'A9' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'f3' that, or an address of the object, is given here as the object of 'f_Run', which doesn't declare what i{{.*}}
	void f4() { m_Member(); m_Member.f_Reset(); m_f(); } }; // C of a member
struct WITHIN AA : CRunsHeld { void f1() { CRunsHeld::operator () (); } }; // C of a base that is declared so
// A copy by a class that says nothing of it.
struct CCopies { CCopies(); CCopies(CCopies const &_o); CCopies &operator = (CCopies const &_o); CF *m_p; }; struct CPlain { CF *m_p; };
struct WITHIN A7 { CF m_f;
	void f1() { CCopies a; a.m_p = &m_f; CCopies b(a); } // W by its constructor
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'A7' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'f1' that, or an address of the object, is given here to parameter 1 of 'CCopies', which doesn't declare so;{{.*}}
	void f2() { CCopies a, b; a.m_p = &m_f; b = a; } // W by its assignment
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'A7' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'f2' that, or an address of the object, is given here as the object of 'operator=', which doesn't declare wh{{.*}}
	void f3() { CPlain a{&m_f}, b(a); b = a; g_b = b.m_p != nullptr; } // C by the compiler's
	void f4() { TCInner<CF> t(fg_Move(m_f)); } // W into a local of a class with the words, a member of which has none
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'A7' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'f4' that, or an address of the object, is put here where it isn't followed; keep it in the object, or only run it there
	void f5() { TCRight<CF> t(fg_Move(m_f)); } }; // C into one that holds it alone
// A number is one by what is read, not by what is made of it.
struct WITHIN A8 { void *m_p; CF m_f; long m_n; A8 *m_pNext; struct COne { void *a; };
	void f1() { g_l = __builtin_bit_cast(long, this); } // W the bits of an address
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'A8' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'f1' that, or an address of the object, is put here where it isn't followed; keep it in the object, or only run it there
	void f2() { g_l = __builtin_bit_cast(long, &m_f); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'A8' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'f2' that, or an address of the object, is put here where it isn't followed; keep it in the object, or only run it there
	void f3() { long n = __builtin_bit_cast(long, m_p); g_l = n; } // W of a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'A8' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'f3' that, or an address of the object, is put here where it isn't followed; keep it in the object, or only run it there
	void f4() { g_l = __builtin_bit_cast(long, COne{m_p}); } // W of an object
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'A8' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'f4' that, or an address of the object, is put here where it isn't followed; keep it in the object, or only run it there
	void f5() { fg_Num((int)__builtin_bit_cast(long, this)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'A8' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'f5' that, or an address of the object, is put here where it isn't followed; keep it in the object, or only run it there
	void f6() { g_l = (long)__builtin_bit_cast(double, m_p); } // W as another number
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'A8' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'f6' that, or an address of the object, is put here where it isn't followed; keep it in the object, or only run it there
	void f7() { void **pp = &m_p; g_l = __builtin_bit_cast(long, pp[m_n]); } // W read by a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'A8' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'f7' that, or an address of the object, is put here where it isn't followed; keep it in the object, or only run it there
	void f8() { g_l = __builtin_bit_cast(long, m_pNext->m_pNext); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'A8' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'f8' that, or an address of the object, is put here where it isn't followed; keep it in the object, or only run it there
	void f9() { void *e = nullptr; g_b = __atomic_compare_exchange(&g_pV, &e, &m_p, false, 0, 0); } // W an atomic that gives a bool
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'A8' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'f9' that, or an address of the object, is kept here in 'g_pV', which never ends; keep it in the object, or only run it there
	void fA() { g_b = __atomic_compare_exchange_n(&m_p, &g_pV, nullptr, false, 0, 0); } // W what it held, where it differs
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'A8' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'fA' that, or an address of the object, is kept here in 'g_pV', which never ends; keep it in the object, or only run it there
	void fB() { void *e = nullptr; g_b = __atomic_compare_exchange_n(g_ppV, &e, m_p, false, 0, 0); } // W at a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'A8' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'fB' that, or an address of the object, is kept here in another object; keep it in the object, or only run it there
	void fC() { long n = m_n; g_l = __builtin_bit_cast(long, n); long *q = &n; g_l = q[m_n] + *q; g_l = m_pNext->m_n; } // C numbers
	void fD() { long e = 0; g_b = __atomic_compare_exchange_n(&g_l, &e, m_n, false, 0, 0); } }; // C
// The end.
struct RUNS B01 { ~B01() { m_f(); } CF m_f; }; // C
struct RUNS B02 { ~B02() { if (m_b) m_f(); } CF m_f; HELD bool m_b; }; // C unless nothing is held
struct RUNS B03 { ~B03() { if (!m_b) return; m_b = false; m_f(); } CF m_f; HELD bool m_b; }; // C
struct RUNS B04 { ~B04() { if (m_b) m_f(); } CF m_f; bool m_b; }; // W a member that declares nothing
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'B04' is declared to run at its end what it still holds (DMibEndRunsContent), but '~B04' can return without having run 'm_f'; run it on every way, but where 'm_f' is null, or where a member declared D{{.*}}
struct RUNS B05 { ~B05() { if (g_b) m_f(); } CF m_f; HELD bool m_b; }; // W by something else
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'B05' is declared to run at its end what it still holds (DMibEndRunsContent), but '~B05' can return without having run 'm_f'; run it on every way, but where 'm_f' is null, or where a member declared D{{.*}}
struct RUNS B06 { ~B06() { if (m_b && g_n) m_f(); } CF m_f; HELD bool m_b; }; // W on one way only
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'B06' is declared to run at its end what it still holds (DMibEndRunsContent), but '~B06' can return without having run 'm_f'; run it on every way, but where 'm_f' is null, or where a member declared D{{.*}}
struct RUNS B07 { ~B07() { m_b = false; if (m_b) m_f(); } CF m_f; HELD bool m_b; }; // W changed before it is asked
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'B07' is declared to run at its end what it still holds (DMibEndRunsContent), but '~B07' can return without having run 'm_f'; run it on every way, but where 'm_f' is null, or where a member declared D{{.*}}
struct RUNS B08 { ~B08() { if (!m_b) m_f(); } CF m_f; HELD bool m_b; }; // W the other way round
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'B08' is declared to run at its end what it still holds (DMibEndRunsContent), but '~B08' can return without having run 'm_f'; run it on every way, but where 'm_f' is null, or where a member declared D{{.*}}
struct RUNS B09 { ~B09() { fg_Any(m_f); } CF m_f; }; // W handed to something else
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'B09' is declared to run at its end what it still holds (DMibEndRunsContent), but '~B09' can return without having run 'm_f'; run it on every way, but where 'm_f' is null, or where a member declared D{{.*}}
struct RUNS B10 { ~B10() {} CF m_f; }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'B10' is declared to run at its end what it still holds (DMibEndRunsContent), but '~B10' can return without having run 'm_f'; run it on every way, but where 'm_f' is null, or where a member declared D{{.*}}
struct RUNS B11 { CF m_f; }; // W no destructor
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'B11' is declared to run at its end what it still holds (DMibEndRunsContent), but no destructor of it is written that runs 'm_f', and the class of 'm_f' isn't declared so
struct RUNS B12 { ~B12() = default; CF m_f; }; // W a defaulted one, and a member whose class doesn't say so
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'B12' is declared to run at its end what it still holds (DMibEndRunsContent), but no destructor of it is written that runs 'm_f', and the class of 'm_f' isn't declared so
struct RUNS B13 { B01 m_a; B02 m_b; }; // C members whose classes do
struct RUNS B14 { ~B14() { if (m_pf) m_pf(); } void (*m_pf)(); }; // C a pointer that is null when nothing is held
struct RUNS B15 { ~B15() { if (m_pf != nullptr) m_pf(); } void (*m_pf)(); }; // C
struct RUNS B16 { ~B16() { if (m_pf == nullptr) m_pf(); } void (*m_pf)(); }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'B16' is declared to run at its end what it still holds (DMibEndRunsContent), but '~B16' can return without having run 'm_pf'; run it on every way, but where 'm_pf' is null, or where a member declared{{.*}}
struct RUNS B17 { ~B17() { m_pf = nullptr; if (m_pf) m_pf(); } void (*m_pf)(); }; // W cleared before
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'B17' is declared to run at its end what it still holds (DMibEndRunsContent), but '~B17' can return without having run 'm_pf'; run it on every way, but where 'm_pf' is null, or where a member declared{{.*}}
struct RUNS B18 { ~B18() { m_f(); } CF m_f; CF m_g; }; // W one of two
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'B18' is declared to run at its end what it still holds (DMibEndRunsContent), but '~B18' can return without having run 'm_g'; run it on every way, but where 'm_g' is null, or where a member declared D{{.*}}
struct RUNS B19 { ~B19() { m_g(); m_f(); } CF m_f; CF m_g; }; // C
struct RUNS B20 { ~B20() { m_f(); } CF m_f; COther m_o; }; // W what another member holds
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'B20' is declared to run at its end what it still holds (DMibEndRunsContent), but whether that is so of what 'm_o' holds can't be told; hold it in a member that can be called, or in one whose class is declared so
struct RUNS B21 { ~B21() { g_n = 0; } int m_n; }; // W nothing to run
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'B21' is declared to run at its end what it still holds (DMibEndRunsContent), but it has no member that can be called
struct RUNS B22 { ~B22(); CF m_f; }; // C only declared: held to it where it is defined
struct RUNS B23 { ~B23(); CF m_f; }; B23::~B23() {} // W defined outside
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'B23' is declared to run at its end what it still holds (DMibEndRunsContent), but '~B23' can return without having run 'm_f'; run it on every way, but where 'm_f' is null, or where a member declared D{{.*}}
struct RUNS B24 : CBaseNo { ~B24() { m_g(); } CF m_g; }; // W a base that isn't declared so
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'B24' is declared to run at its end what it still holds (DMibEndRunsContent), but its base 'CBaseNo' isn't declared so; declare it there too, if its end does
struct RUNS B25 { ~B25() { while (m_b) { m_b = false; m_f(); } } CF m_f; HELD bool m_b; }; // C
struct RUNS B26 { ~B26() { try { fg_Num(1); m_f(); } catch (...) { } } CF m_f; }; // W not where the call before it throws
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'B26' is declared to run at its end what it still holds (DMibEndRunsContent), but '~B26' can return without having run 'm_f'; run it on every way, but where 'm_f' is null, or where a member declared D{{.*}}
struct RUNS B27 { ~B27() { g_F(); } CF m_f; }; // W another one is run
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'B27' is declared to run at its end what it still holds (DMibEndRunsContent), but '~B27' can return without having run 'm_f'; run it on every way, but where 'm_f' is null, or where a member declared D{{.*}}
struct RUNS B28 { ~B28() { m_p->m_f(); } CF m_f; B01 *m_p; }; // W the member of another object
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'B28' is declared to run at its end what it still holds (DMibEndRunsContent), but '~B28' can return without having run 'm_f'; run it on every way, but where 'm_f' is null, or where a member declared D{{.*}}
struct RUNS B29 { ~B29() { bool b = m_b; if (b) m_f(); } CF m_f; HELD bool m_b; }; // W known: by a copy of it: not read
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'B29' is declared to run at its end what it still holds (DMibEndRunsContent), but '~B29' can return without having run 'm_f'; run it on every way, but where 'm_f' is null, or where a member declared D{{.*}}
struct CCalls { void operator () (); }; struct CDerivedF : CF { }; struct CTwoF : CCalls { CTwoF(CTwoF &&); void *m_p; };
struct RUNS B31 { ~B31() { m_f(); } CDerivedF m_f; }; // C by the call operator of its base
struct RUNS B32 { ~B32() { if (m_b) m_f(); } CTwoF m_f; HELD bool m_b; }; // C
struct RUNS B33 { ~B33() { static_cast<CF &>(m_f); } CDerivedF m_f; }; // W named only
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'B33' is declared to run at its end what it still holds (DMibEndRunsContent), but '~B33' can return without having run 'm_f'; run it on every way, but where 'm_f' is null, or where a member declared D{{.*}}
struct RUNS B34 { void f_Run() { m_f(); } ~B34() { f_Run(); } CF m_f; }; // W known: by a function of the class: not read
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'B34' is declared to run at its end what it still holds (DMibEndRunsContent), but '~B34' can return without having run 'm_f'; run it on every way, but where 'm_f' is null, or where a member declared D{{.*}}
struct RUNS B35 { ~B35() { for (int i = 0; i < 1; ++i) m_f(); } CF m_f; }; // W known: in a loop, which can run no round
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'B35' is declared to run at its end what it still holds (DMibEndRunsContent), but '~B35' can return without having run 'm_f'; run it on every way, but where 'm_f' is null, or where a member declared D{{.*}}
struct RUNS B30 { ~B30() { m_f(); } CF m_f; CF &m_r; CF *m_p; int m_n; }; // C what is only referred to isn't held
// What tells that something is held.
struct WITHIN RUNS C1 { HELD bool m_b; CF m_f; ~C1() { if (m_b) m_f(); }
	C1(CF &&_f) : m_b(true), m_f(fg_Move(_f)) {} // C
	C1(CF &&_f, int) : m_b(false), m_f(fg_Move(_f)) {} // W said to be nothing
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: 'm_b' is declared to tell whether its object holds what its end has to run (DMibTellsContentHeld), but 'C1' can put something into the object without setting it; set it there, or take it from the object that it is moved out of
	C1(CF &&_f, bool _b) : m_b(_b), m_f(fg_Move(_f)) {} // W not told
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: 'm_b' is declared to tell whether its object holds what its end has to run (DMibTellsContentHeld), but 'C1' can put something into the object without setting it; set it there, or take it from the object that it is moved out of
	C1(CF &&_f, char) : m_f(fg_Move(_f)) {} // W not set
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: 'm_b' is declared to tell whether its object holds what its end has to run (DMibTellsContentHeld), but 'C1' can put something into the object without setting it; set it there, or take it from the object that it is moved out of
	C1(CF &&_f, short) : m_f(fg_Move(_f)) { if (g_n) m_b = true; } // W on one way only
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: 'm_b' is declared to tell whether its object holds what its end has to run (DMibTellsContentHeld), but 'C1' can put something into the object without setting it; set it there, or take it from the object that it is moved out of
	C1(CF &&_f, long) : C1(fg_Move(_f)) {} // C
	C1() : m_b(false), m_f(fg_Other()) {} // C nothing was given
	C1(C1 &&_o) : m_b(_o.m_b), m_f(fg_Move(_o.m_f)) { _o.m_b = false; } // C as the one it is moved out of
	C1 &operator = (C1 &&_o) { m_f = fg_Move(_o.m_f); m_b = _o.m_b; _o.m_b = false; return *this; } // C
	void f_Set(CF &&_f) { m_f = fg_Move(_f); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:7: warning: 'm_b' is declared to tell whether its object holds what its end has to run (DMibTellsContentHeld), but 'f_Set' can put something into the object without setting it; set it there, or take it from the object that it is moved out of
	void f_Set2(CF &&_f) { m_f = fg_Move(_f); m_b = 1; } // C
	void f_Set3(CF const &_f) { if (g_n) { m_f = _f; m_b = true; } } // C
	void f_Clear() { m_b = false; } // C given up: what is held isn't run any more, whether it is still there or not
	void f_Arm() { m_b = true; } // W set without anything put in
// CHECK-MESSAGES: :[[@LINE-1]]:7: warning: 'm_b' is declared to tell whether its object holds what its end has to run (DMibTellsContentHeld), but 'f_Arm' can set it without putting anything into the object; set it only where something is put there
	void f_Arm2() { if (!m_b) { m_b = true; m_b = false; } } // C
	C1(int) : m_b(true), m_f(fg_Other()) {} // W the same in a constructor
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: 'm_b' is declared to tell whether its object holds what its end has to run (DMibTellsContentHeld), but 'C1' can set it without putting anything into the object; set it only where something is put there
	void f_Take(C1 &_o) { m_b = _o.m_b; } // W said for another object's, which isn't taken
// CHECK-MESSAGES: :[[@LINE-1]]:7: warning: 'm_b' is declared to tell whether its object holds what its end has to run (DMibTellsContentHeld), but 'f_Take' can set it without putting anything into the object; set it only where something is put there
	void f_Clear2(CF &&_f) { m_f = fg_Move(_f); m_b = true; f_Clear(); } }; // C
struct WITHIN RUNS C3 { HELD bool m_b; HELD bool m_c; CF m_f; ~C3() { if (m_b && m_c) m_f(); } // C two: each gives up what is held
	C3(CF &&_f) : m_b(true), m_c(true), m_f(fg_Move(_f)) {} // C
	C3(CF &&_f, int) : m_b(true), m_c(false), m_f(fg_Move(_f)) {} // W one of the two
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: 'm_c' is declared to tell whether its object holds what its end has to run (DMibTellsContentHeld), but 'C3' can put something into the object without setting it; set it there, or take it from the object that it is moved out of
	C3(CF &&_f, char) : m_b(false), m_c(false), m_f(fg_Move(_f)) {} }; // W neither
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: 'm_b' is declared to tell whether its object holds what its end has to run (DMibTellsContentHeld), but 'C3' can put something into the object without setting it; set it there, or take it from the object that it is moved out of
struct RUNS C2 { ~C2() { m_f(); } CF m_f; HELD int m_n; HELD void f(); }; // W W not of a member that is a bool
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'm_n' is declared with an annotation ('malterlib-tells-content-held') on a declaration kind it isn't for: it credits nothing; see the annotation's documentation for where it is written
// CHECK-MESSAGES: :[[@LINE-2]]:67: warning: 'f' is declared with an annotation ('malterlib-tells-content-held') on a declaration kind it isn't for: it credits nothing; see the annotation's documentation for where it is written
struct C4 { HELD bool m_b; }; // W a class with neither word: it tells nothing
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_b' is declared with an annotation ('malterlib-tells-content-held') on a declaration kind it isn't for: it credits nothing; see the annotation's documentation for where it is written
struct RUNS C5 { ~C5() { m_f(); } CF m_f; struct { HELD bool m_b; } m_s; }; // W a member's class with neither
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: 'm_b' is declared with an annotation ('malterlib-tells-content-held') on a declaration kind it isn't for: it credits nothing; see the annotation's documentation for where it is written
template <typename T> struct RUNS TC6 { ~TC6() { if (m_b) m_f(); } CF m_f; HELD T m_b; }; TC6<bool> g_C6; // C a type that is a bool where it is used
template <typename T> struct RUNS TC7 { ~TC7() { m_f(); } CF m_f; HELD T m_b; }; TC7<int> g_C7; // W and one that isn't
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: 'm_b' is declared with an annotation ('malterlib-tells-content-held') on a declaration kind it isn't for: it credits nothing; see the annotation's documentation for where it is written
template <typename T> struct TC8 { HELD T m_b; }; // W neither word, never used
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'm_b' is declared with an annotation ('malterlib-tells-content-held') on a declaration kind it isn't for: it credits nothing; see the annotation's documentation for where it is written
// The function that makes one.
struct CMake {
	A1 f1(COPY CF &&_f) { return A1(fg_Move(_f)); } // C
	A1 f2(COPY CF &&_f) { g_F = _f; return A1(fg_Move(_f)); } // W kept elsewhere too
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: '_f' of 'f2' is declared to be copied into the result (DMibResultHoldsCopyOfArgument), which keeps it within itself, but it is given here to parameter 1 of 'operator=', which doesn't declare so; put it only into the result
	A1 f3(COPY CF &&_f) { fg_Any(_f); return A1(fg_Move(_f)); } // W given on
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: '_f' of 'f3' is declared to be copied into the result (DMibResultHoldsCopyOfArgument), which keeps it within itself, but it is given here to parameter 1 of 'fg_Any', which doesn't declare so; put it only into the result
	A1 f4(COPY CF &&_f) { A1 a(fg_Move(_f)); return a; } // C
	A1 f5(COPY CF &&_f) { A1 a(fg_Move(_f)); a.f12(); return a; } // W a function of the class: not followed here
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: '_f' of 'f5' is declared to be copied into the result (DMibResultHoldsCopyOfArgument), which keeps it within itself, but it is given here as the object of 'f12', which doesn't declare what it does wit{{.*}}
	A1 f6(COPY CF &&_f, CF &_g) { g_pF = &_g; return A1(fg_Move(_f)); } // C the other argument
	A1 f7(COPY CF &&_f); // C only declared
	A1 f8(COPY CF _f) { return A1(fg_Move(_f)); } // C by value
	A1 f9(COPY CF &&_f) { g_pF = &_f; return A1(fg_Move(_f)); } // W its address
// CHECK-MESSAGES-ON: :[[@LINE-1]]:31: warning: '_f' is declared to be copied into the result (DMibResultHoldsCopyOfArgument), but what it designates is itself kept here, by its address or a reference to it; copy or move its value, or declare it DMibKeepsArgument
// CHECK-MESSAGES: :[[@LINE-2]]:31: warning: '_f' of 'f9' is declared to be copied into the result (DMibResultHoldsCopyOfArgument), which keeps it within itself, but it is kept here in 'g_pF', which never ends; put it only into the result
	COther fA(COPY CF &&_f) { g_F = _f; return COther{_f}; } // C a result without the word: as before
	A1 fB(COPY CF &&_f) { return f7(fg_Move(_f)); } // C made by another one, that is declared so
	A1 fC(COPY CF &&_f) { A1 a(f7(fg_Move(_f))); return a; } // C the same, by a local
	A1 f_None(CF &&_f); A1 fD(COPY CF &&_f) { return f_None(fg_Move(_f)); } // W by one that declares nothing
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: '_f' of 'fD' is declared to be copied into the result (DMibResultHoldsCopyOfArgument), which keeps it within itself, but it is given here to parameter 1 of 'f_None', which doesn't declare so; put it only into the result
	A1 f_Both(COPY DMibKeepsArgument CF &&_f); A1 fE(COPY CF &&_f) { return f_Both(fg_Move(_f)); } // W by one that keeps it too
// CHECK-MESSAGES-ON: :[[@LINE-1]]:81: warning: '_f' is declared to be copied into the result (DMibResultHoldsCopyOfArgument), but what it designates is itself returned here, by its address or a reference to it; copy or move its value, or declare it DMibKeepsArgument
// CHECK-MESSAGES: :[[@LINE-2]]:81: warning: '_f' of 'fE' is declared to be copied into the result (DMibResultHoldsCopyOfArgument), which keeps it within itself, but it is given here to parameter 1 of 'f_Both', which keeps it; put it only into the result
	A1 f_Two(COPY CF &&_f, CF &_g); A1 fF(COPY CF &&_f) { return f_Two(fg_Move(_f), _f); } // W and given to another parameter
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: '_f' of 'fF' is declared to be copied into the result (DMibResultHoldsCopyOfArgument), which keeps it within itself, but it is given here to parameter 1 of 'f_Two', which doesn't declare so; put it only into the result
	COther f_Other(COPY CF const &_f); A1 fG(COPY CF &&_f) { f_Other(_f); return A1(fg_Move(_f)); } // W into what doesn't keep it within
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: '_f' of 'fG' is declared to be copied into the result (DMibResultHoldsCopyOfArgument), which keeps it within itself, but it is given here to parameter 1 of 'f_Other', which doesn't declare so; put it only into the result
	A1 fH(COPY CF &&_f) { g_l = __builtin_bit_cast(long, &_f); return A1(fg_Move(_f)); } // W its address as a number
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: '_f' of 'fH' is declared to be copied into the result (DMibResultHoldsCopyOfArgument), which keeps it within itself, but it is put here where it isn't followed; put it only into the result
	A1 fI(COPY CF &&_f) { TCInner<CF> t(fg_Move(_f)); return A1(fg_Move(_f)); } // W into a local whose class has the words, and a member of one that has none
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: '_f' of 'fI' is declared to be copied into the result (DMibResultHoldsCopyOfArgument), which keeps it within itself, but it is put here where it isn't followed; put it only into the result
	A1 fJ(COPY CF &&_f) { TCRight<CF> t(fg_Move(_f)); return A1(fg_Move(_f)); } // C into one that holds it alone
};
WITHIN int g_Wrong1; RUNS void fg_Wrong2(); void fg_Wrong3(WITHIN int _n); enum RUNS EWrong { }; // W four
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: 'g_Wrong1' is declared with an annotation ('malterlib-keeps-content-within') on a declaration kind it isn't for: it credits nothing; see the annotation's documentation for where it is written
// CHECK-MESSAGES: :[[@LINE-2]]:32: warning: 'fg_Wrong2' is declared with an annotation ('malterlib-end-runs-content') on a declaration kind it isn't for: it credits nothing; see the annotation's documentation for where it is written
// CHECK-MESSAGES: :[[@LINE-3]]:71: warning: '_n' is declared with an annotation ('malterlib-keeps-content-within') on a declaration kind it isn't for: it credits nothing; see the annotation's documentation for where it is written
// CHECK-MESSAGES: :[[@LINE-4]]:86: warning: 'EWrong' is declared with an annotation ('malterlib-end-runs-content') on a declaration kind it isn't for (a type alias, an enumeration, or a class where it has no class form): it credits nothing; ann{{.*}}
