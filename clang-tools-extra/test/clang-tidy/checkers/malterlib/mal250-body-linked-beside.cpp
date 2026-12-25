// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: false}}" -- -fblocks -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -fblocks -I %S/Inputs

// DMibLinkedBeside: no address of the entry, or the link, is kept but by a link of the entry that is linked, by the flow
// engine (CFlowEngine::leavesBody), at the default options too. W: reported; C: clean.
#include "malterlib-runs-in-place.h"
#include "malterlib-actor-phase.h"
using namespace NMib::NContainer;
// (The words as the check knows them; the framework doesn't declare them yet.)
#define BESIDE [[clang::annotate("malterlib-linked-beside")]]
#define ONLY [[clang::annotate("malterlib-only-compared")]]
#define ADDS DMibAddsEntry
#define NEW DMibUnlinksEntry
#define RUNS DMibRunsGivenFunctionInPlace
template <typename T> void fg_Copies(T const &_v); template <typename F> void fg_Run(RUNS F &&_f) { _f(); }
struct CLnk { CLnk *m_pNext; CLnk *m_pPrev; static CLnk *s_p; void f_Und(CLnk *_p); void f_Unlink(); CLnk *f_GetPrev() const;
	void f_Link(BESIDE CLnk *_p) { m_pNext = _p->m_pNext; m_pPrev = _p; _p->m_pNext->m_pPrev = this; _p->m_pNext = this; } // C the link's own function
	void f_Keep(BESIDE CLnk *_p) { s_p = _p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: '_p' of 'f_Keep' is declared to be an entry that another one is linked beside (DMibLinkedBeside), but its address is kept here in 's_p', which never e{{.*}}
	void f_Self(BESIDE CLnk *_p) { _p->m_pNext = _p; } // C its own link
};
struct CE { int m_V; int *m_p; }; struct CN { CN *m_pNx; CN *m_pPv; CLnk m_L; CE m_e; int m_V; CN *f_Self(); };
inline CLnk *g_pL; inline CN *g_pN; inline CN g_N; inline CLnk g_L; inline CE *g_pE; bool fg_Eq(ONLY CN *_a, ONLY CN *_b);
template <typename T> struct DMibEntryContainer(T) TCLk { T *m_pFirst; static T *s_p; static CLnk *fsp_Un(T *_p); DMibUnverified static CLnk *fsp_Link(BESIDE T *_p) { return (CLnk *)((char *)_p + 16); }
	ADDS void a01(NEW T *_pNew, BESIDE T *_pAt) { _pNew->m_pNx = _pAt; } // C the link of the new entry
	ADDS void a02(NEW T *_pNew, BESIDE T *_pAt) { _pNew->m_L.m_pNext = &_pAt->m_L; } // C
	ADDS void a03(NEW T *_pNew, BESIDE T *_pAt) { if (_pNew == _pAt || fg_Eq(_pNew, _pAt)) return; CLnk *p = fsp_Link(_pNew); p->f_Unlink(); p->f_Link(fsp_Link(_pAt)); } // C by functions that are declared so
	ADDS void a04(NEW T *_pNew, BESIDE T *_pAt) { if (T *q = _pAt->m_pNx; q) q->m_pPv = _pNew; _pAt->m_pNx = _pNew; _pNew->m_pNx = nullptr; } // C
	ADDS void a05(NEW T *_pNew, BESIDE T *_pAt) { [&] { _pNew->m_pNx = _pAt; }(); fg_Run([&] { _pNew->m_pPv = _pAt; }); } // C in closures
	ADDS void a06(NEW T *_pNew, BESIDE T *_pAt) { T *q = _pAt; q = m_pFirst; g_pN = q; } // C a name that is given another
	ADDS void b01(NEW T *_pNew, BESIDE T *_pAt) { g_pN = _pAt; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: '_pAt' of 'b01' is declared to be an entry that another one is linked beside (DMibLinkedBeside), but its address is kept here in 'g_pN', which never e{{.*}}
	ADDS void b03(NEW T *_pNew, BESIDE T *_pAt) { T *q; g_pN = (q = _pAt); } // W the value of an assignment
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: '_pAt' of 'b03' is declared to be an entry that another one is linked beside (DMibLinkedBeside), but its address is kept here in 'g_pN', which never e{{.*}}
	ADDS void b06(NEW T *_pNew, BESIDE T *_pAt) { g_N.m_pNx = _pAt; } // W the link of a global node
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: '_pAt' of 'b06' is declared to be an entry that another one is linked beside (DMibLinkedBeside), but its address is kept here in 'g_N', which never en{{.*}}
	ADDS void b07(NEW T *_pNew, BESIDE T *_pAt) { static T s_N; s_N.m_pNx = _pAt; } // W of a static one
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: '_pAt' of 'b07' is declared to be an entry that another one is linked beside (DMibLinkedBeside), but its address is kept here in 's_N', which never en{{.*}}
	ADDS void b08(NEW T *_pNew, BESIDE T *_pAt) { T *&r = g_pN; r = _pAt; } // W by a reference
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: '_pAt' of 'b08' is declared to be an entry that another one is linked beside (DMibLinkedBeside), but its address is kept here in 'g_pN', which never e{{.*}}
	ADDS void b09(NEW T *_pNew, BESIDE T *_pAt) { auto &r = g_pN; r = _pAt; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: '_pAt' of 'b09' is declared to be an entry that another one is linked beside (DMibLinkedBeside), but its address is kept here in 'g_pN', which never e{{.*}}
	ADDS void b10(NEW T *_pNew, BESIDE T *_pAt) { T *&r = *&m_pFirst; r = _pAt; } // W the list's own first
// CHECK-MESSAGES: :[[@LINE-1]]:72: warning: '_pAt' of 'b10' is declared to be an entry that another one is linked beside (DMibLinkedBeside), but its address is kept here in 'm_pFirst'; keep it o{{.*}}
	ADDS void b11(NEW T *_pNew, BESIDE T *_pAt) { static T *s_q; s_q = _pAt; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: '_pAt' of 'b11' is declared to be an entry that another one is linked beside (DMibLinkedBeside), but its address is kept here in 's_q', which never en{{.*}}
	ADDS void b12(NEW T *_pNew, BESIDE T *_pAt, T *&_pOut) { _pOut = _pAt; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: '_pAt' of 'b12' is declared to be an entry that another one is linked beside (DMibLinkedBeside), but its address is kept here in what '_pOut' leads to{{.*}}
	ADDS void b13(NEW T *_pNew, BESIDE T *_pAt) { fsp_Link(_pNew)->f_Und(fsp_Link(_pAt)); } // W to a parameter that tells nothing
// CHECK-MESSAGES: :[[@LINE-1]]:71: warning: '_pAt' of 'b13' is declared to be an entry that another one is linked beside (DMibLinkedBeside), but its address is given here to parameter 1 of 'f_Un{{.*}}
	ADDS void b14(NEW T *_pNew, BESIDE T *_pAt) { g_L.m_pNext = &_pAt->m_L; } // W a global link
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: '_pAt' of 'b14' is declared to be an entry that another one is linked beside (DMibLinkedBeside), but its address is kept here in 'g_L', which never en{{.*}}
	ADDS void b15(NEW T *_pNew, BESIDE T *_pAt) { s_p = _pAt; } // W a static of the class
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: '_pAt' of 'b15' is declared to be an entry that another one is linked beside (DMibLinkedBeside), but its address is kept here in 's_p', which never en{{.*}}
	ADDS void b16(NEW T *_pNew, BESIDE T *_pAt) { throw _pAt; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: '_pAt' of 'b16' is declared to be an entry that another one is linked beside (DMibLinkedBeside), but its address is thrown here; keep it only in a lin{{.*}}
	ADDS void b17(NEW T *_pNew, BESIDE T *_pAt) { g_pE = &_pAt->m_e; } // W a part of it
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: '_pAt' of 'b17' is declared to be an entry that another one is linked beside (DMibLinkedBeside), but its address is kept here in 'g_pE', which never e{{.*}}
	ADDS void b18(NEW T *_pNew, BESIDE T *_pAt) { g_pN = (_pNew, _pAt); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: '_pAt' of 'b18' is declared to be an entry that another one is linked beside (DMibLinkedBeside), but its address is kept here in 'g_pN', which never e{{.*}}
	ADDS void b19(NEW T *_pNew, BESIDE T *_pAt) { g_pN = _pNew ? _pAt : nullptr; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: '_pAt' of 'b19' is declared to be an entry that another one is linked beside (DMibLinkedBeside), but its address is kept here in 'g_pN', which never e{{.*}}
	ADDS void b20(NEW T *_pNew, BESIDE T *_pAt) { g_pL = fsp_Link(_pAt); } // W its link
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: '_pAt' of 'b20' is declared to be an entry that another one is linked beside (DMibLinkedBeside), but its address is kept here in 'g_pL', which never e{{.*}}
	ADDS void b21(NEW T *_pNew, BESIDE T *_pAt) { fsp_Un(_pAt); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: '_pAt' of 'b21' is declared to be an entry that another one is linked beside (DMibLinkedBeside), but its address is given here to parameter 1 of 'fsp_{{.*}}
	ADDS void b22(NEW T *_pNew, BESIDE T *_pAt) { while (T *q = _pAt) { g_pN = q; break; } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:77: warning: '_pAt' of 'b22' is declared to be an entry that another one is linked beside (DMibLinkedBeside), but its address is kept here in 'g_pN', which never e{{.*}}
	ADDS void b23(NEW T *_pNew, BESIDE T *_pAt) { unsigned long n = (unsigned long)_pAt; g_pN = (T *)n; } // W by a number
// CHECK-MESSAGES: :[[@LINE-1]]:94: warning: '_pAt' of 'b23' is declared to be an entry that another one is linked beside (DMibLinkedBeside), but its address is kept here in 'g_pN', which never e{{.*}}
	ADDS void b24(NEW T *_pNew, BESIDE T *_pAt) { for (T *q = _pAt; q; q = q->m_pNx) g_pN = q; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:90: warning: '_pAt' of 'b24' is declared to be an entry that another one is linked beside (DMibLinkedBeside), but its address is kept here in 'g_pN', which never e{{.*}}
	ADDS void b25(NEW T *_pNew, BESIDE T *_pAt) { _pNew->m_pNx->m_pPv = _pAt; } // W the link of another entry
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: '_pAt' of 'b25' is declared to be an entry that another one is linked beside (DMibLinkedBeside), but its address is kept here in another object; keep {{.*}}
	ADDS void b26(NEW T *_pNew, BESIDE T *_pAt) { fg_Run([&] { g_pN = _pAt; }); } // W in a closure
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: '_pAt' of 'b26' is declared to be an entry that another one is linked beside (DMibLinkedBeside), but its address is kept here in 'g_pN', which never e{{.*}}
	ADDS T *b27(NEW T *_pNew, BESIDE T *_pAt) { return _pAt; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: '_pAt' of 'b27' is declared to be an entry that another one is linked beside (DMibLinkedBeside), but its address is returned here; keep it only in a l{{.*}}
	// Not told yet. Read back out of what isn't the body's own; through a pointer to a function; its own function; what it holds; what is written; the pointer itself by a reference to const.
	ADDS void c02(NEW T *_pNew, BESIDE T *_pAt) { g_pN = _pNew->m_pNx = _pAt; } // C ?
	ADDS T *c04(NEW T *_pNew, BESIDE T *_pAt) { return _pNew->m_pNx = _pAt; } // C ?
	ADDS void c05(NEW T *_pNew, BESIDE T *_pAt, void (*_pf)(T *)) { _pf(_pAt); } // C ?
	ADDS void c06(NEW T *_pNew, BESIDE T *_pAt) { _pAt->~T(); } // C ?
	ADDS void c07(NEW T *_pNew, BESIDE T *_pAt) { g_L = _pAt->m_L; } // C ?
	ADDS void c08(NEW T *_pNew, BESIDE T *_pAt) { (_pNew->m_pNx = _pAt)->m_V = m_pFirst->m_V; } // C ?
	ADDS void c09(NEW T *_pNew, BESIDE T *_pAt) { fg_Copies(_pAt); } // C ?
	virtual void d01(NEW T *_pNew, BESIDE T *_pAt);
};
template struct TCLk<CN>;
struct CDv : TCLk<CN> { void d01(NEW CN *_pNew, CN *_pAt) override { g_pN = _pAt; } }; // W an override inherits the word
// CHECK-MESSAGES: :[[@LINE-1]]:77: warning: '_pAt' of 'd01' is declared to be an entry that another one is linked beside (DMibLinkedBeside), but its address is kept here in 'g_pN', which never e{{.*}}
