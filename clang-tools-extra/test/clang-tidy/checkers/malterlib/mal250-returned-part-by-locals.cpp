// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: false}}" -- -fblocks -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=,ON %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -fblocks -I %S/Inputs

// What a function declared DMibReturnsReachable() gives of a local pointer declared const that it is given by reference is judged by what the
// pointer holds: the call can't point it elsewhere. Never what can be the pointer itself, which ends here. W: reported; C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
#define PART DMibReturnsPart()
#define REACH DMibReturnsReachable()
struct CB { int m_b; }; struct CV : CB { int m_n; CV *m_pN; }; typedef unsigned char uint8; extern CV *g_pV; extern CV **g_ppV; struct CO { CV *m_p; };
template <typename T, typename P> T &fg_Val(REACH P &&_p) { return **_p; } // C
CV *const &fg_Slot(REACH CV *const &_p); void fg_Change(CV **&_p); void const *fg_Addr(REACH CV *const &_p) { return &_p; } CV const *const &fg_Same(REACH CV *const &_p) { return _p; } char *fg_Bytes(REACH CV *const &_p); CO const &fg_Over(REACH CV *const &_p);
CV &fg_Of(REACH CV *const &_p); CV *fg_OfP(REACH CV *const &_p); CB &fg_Base(REACH CV *const &_p); void const *fg_PartV(PART CV *const &_p) { return &_p; } CV *&fg_Deep(REACH CV **const &_p); CV &fg_Moves(REACH CV *&_p); CV *fg_New(REACH CV *&_p); void fg_LookP(CV *const &_p);
CV &fg_Own(REACH CV *const &_p);
struct CR { alignas(8) uint8 m_S[16]; CV *m_pV; int m_n;
	REACH CV &c01() { CV **const p = (CV **)m_S; return fg_Val<CV>(p); } // C a variant's member that is a reference
	REACH CV &c02(bool _b) { CV **const p = _b ? (CV **)m_S : &g_pV; return fg_Val<CV>(p); } // W one of its values
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: 'c02' is declared to return what is reachable from what it is given (DMibReturnsReachable), but what it returns here may not be; return only null, wha{{.*}}
	REACH CV &c03(bool _b) { CV **const p = _b ? (CV **)m_S : (CV **)(m_S + 8); return fg_Val<CV>(p); } // C
	REACH CV &c04() { CV **p = (CV **)m_S; fg_Change(p); return *fg_Deep(p); } // W changed before
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: 'c04' is declared to return what is reachable from what it is given (DMibReturnsReachable), but what it returns here may not be; return only null, wha{{.*}}
	REACH CV &c05() { CV **const p = &g_pV; return fg_Val<CV>(p); } // W what a static object leads to
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'c05' is declared to return what is reachable from what it is given (DMibReturnsReachable), but what it returns here may not be; return only null, wha{{.*}}
	REACH CV *const &c06() { CV *const p = m_pV; return fg_Slot(p); } // W the local pointer itself
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'c06' is declared to return what is reachable from what it is given (DMibReturnsReachable), but what it returns here may not be; return only null, wha{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:54: warning: 'p' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or DMibForwardsArgument, a forwar{{.*}}
	REACH CV &c07(int _n) { CV *p = m_pV; for (; _n; --_n) if (_n == 3) return fg_Of(p); return *p; } // W known: *p itself, as the address of p is given
// CHECK-MESSAGES: :[[@LINE-1]]:77: warning: 'c07' is declared to return what is reachable from what it is given (DMibReturnsReachable), but what it returns here may not be; return only null, wha{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:94: warning: 'c07' is declared to return what is reachable from what it is given (DMibReturnsReachable), but what it returns here may not be; return only null, wha{{.*}}
	REACH void const *c08() { CV *const p = m_pV; return fg_Addr(p); } // W its address
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'c08' is declared to return what is reachable from what it is given (DMibReturnsReachable), but what it returns here may not be; return only null, wha{{.*}}
	REACH CV const *const &c09() { CV *const p = m_pV; return fg_Same(p); } // W it by a similar type
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 'c09' is declared to return what is reachable from what it is given (DMibReturnsReachable), but what it returns here may not be; return only null, wha{{.*}}
	REACH char *c10() { CV *const p = m_pV; return fg_Bytes(p); } // W its bytes
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'c10' is declared to return what is reachable from what it is given (DMibReturnsReachable), but what it returns here may not be; return only null, wha{{.*}}
	REACH CO const &c11() { CV *const p = m_pV; return fg_Over(p); } // W a class read over it
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'c11' is declared to return what is reachable from what it is given (DMibReturnsReachable), but what it returns here may not be; return only null, wha{{.*}}
	REACH void const *c12() { CV *const p = m_pV; return fg_PartV(p); } // W a part of it is it
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'c12' is declared to return what is reachable from what it is given (DMibReturnsReachable), but what it returns here may not be; return only null, wha{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:55: warning: 'p' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or DMibForwardsArgument, a forwar{{.*}}
	REACH CV &c13() { CV *const p = m_pV; return fg_Of(p); } // C
	REACH CV *c14() { CV *const p = m_pV; return fg_OfP(p); } // C
	REACH CB &c15() { CV *const p = m_pV; return fg_Base(p); } // C a base of it
	REACH CV *&c16() { CV **const p = (CV **)m_S; return fg_Deep(p); } // C the pointer that it points to
	REACH CV &c18() { CV *const p = g_pV; return fg_Of(p); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'c18' is declared to return what is reachable from what it is given (DMibReturnsReachable), but what it returns here may not be; return only null, wha{{.*}}
	REACH CV &c19() { CV *p = m_pV; CV *&r = p; r = g_pV; return fg_Of(p); } // W changed by another name
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: 'c19' is declared to return what is reachable from what it is given (DMibReturnsReachable), but what it returns here may not be; return only null, wha{{.*}}
	REACH CV &c20() { CV *p = m_pV; return fg_Moves(p); } // W the call can point it elsewhere
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'c20' is declared to return what is reachable from what it is given (DMibReturnsReachable), but what it returns here may not be; return only null, wha{{.*}}
	REACH CV *c21() { CV *p = m_pV; return fg_New(p); } // W a node that is put before the pointer is no part of this
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'c21' is declared to return what is reachable from what it is given (DMibReturnsReachable), but what it returns here may not be; return only null, wha{{.*}}
	REACH CV *c22() { return fg_New(m_pV); } // C before the object's own pointer
	REACH CV &c23() { CV **p = (CV **)m_S; return fg_Val<CV>(p); } // W the same: declare it const
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'c23' is declared to return what is reachable from what it is given (DMibReturnsReachable), but what it returns here may not be; return only null, wha{{.*}}
	REACH CV &c24() { CV *p = m_pV; auto f = [&] { p = g_pV; }; f(); return fg_Of(p); } // W changed by a closure
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: 'c24' is declared to return what is reachable from what it is given (DMibReturnsReachable), but what it returns here may not be; return only null, wha{{.*}}
	REACH CV &c25() { CV *p = m_pV; p = p->m_pN; return fg_Of(p); } // W known: a value made of the pointer itself
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'c25' is declared to return what is reachable from what it is given (DMibReturnsReachable), but what it returns here may not be; return only null, wha{{.*}}
	REACH CV &c26() { CV *const p = m_n ? m_pV : nullptr; return fg_Of(p); } // C
	REACH CV &c27() { CV *p = m_pV; return fg_Of(p); } // W one that isn't const: a callee can cast that of the reference away
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'c27' is declared to return what is reachable from what it is given (DMibReturnsReachable), but what it returns here may not be; return only null, wha{{.*}}
	REACH CV &c28() { CV *const p = m_pV; return fg_Own(p); } // C the callee is reported, which reads the pointer's own bytes
};
// Bodies that read the bytes of the pointer that they are given by reference (R431 (a)).
CV &fg_Own(REACH CV *const &_p) { return (CV &)_p; } // W as what it points to
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'fg_Own' is declared to return what is reachable from what it is given (DMibReturnsReachable), but what it returns here may not be; return only null, {{.*}}
CO const &e02(REACH CV *const &_p) { return (CO const &)_p; } // W as another class
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'e02' is declared to return what is reachable from what it is given (DMibReturnsReachable), but what it returns here may not be; return only null, wha{{.*}}
CV &e03(REACH CV *const &_p) { return *(CV *)&_p; } // W by its address
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'e03' is declared to return what is reachable from what it is given (DMibReturnsReachable), but what it returns here may not be; return only null, wha{{.*}}
CV &e04(REACH CV *const &_p) { void const *v = &_p; return *(CV *)v; } // W by a local
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 'e04' is declared to return what is reachable from what it is given (DMibReturnsReachable), but what it returns here may not be; return only null, wha{{.*}}
CV const &e05(REACH CV *&_p) { return reinterpret_cast<CV const &>(_p); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'e05' is declared to return what is reachable from what it is given (DMibReturnsReachable), but what it returns here may not be; return only null, wha{{.*}}
CV &e06(REACH CV *const *_pp) { return *(CV *)_pp; } // C bytes of what a pointer by value points to: the word holds
CV &e07(REACH CV *const &_p) { return e06(&_p); } // W given on by its address
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'e07' is declared to return what is reachable from what it is given (DMibReturnsReachable), but what it returns here may not be; return only null, wha{{.*}}
CV &e08(REACH CV *const &_p) { return *_p; } // C
CV &e09(REACH CV **const &_p) { return **_p; } // C
CB &e10(REACH CV *const &_p) { return *_p; } // C a base
CV &e11(REACH CB *const &_p) { return *(CV *)_p; } // C what it points to, as another type
CV *const &e12(REACH CV *const &_p) { return _p; } // C the pointer itself: the caller's
CV &e13(REACH CV *const &_p) { return fg_Of(_p); } // C given on by reference
void const *e14(REACH CV *const &_p) { return &_p; } // C its address: the caller's
CV &e15(REACH unsigned char *const &_p) { return *(CV *)_p; } // C bytes that it points to
CV &e16(REACH CV *const &_p) { return *(CV *)(void *)&_p; } // W through void
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'e16' is declared to return what is reachable from what it is given (DMibReturnsReachable), but what it returns here may not be; return only null, wha{{.*}}
CV &e17(REACH CV *const &_p) { return *(CV *)&reinterpret_cast<unsigned char const &>(_p); } // W through its bytes
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'e17' is declared to return what is reachable from what it is given (DMibReturnsReachable), but what it returns here may not be; return only null, wha{{.*}}
