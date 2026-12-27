// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: false}}" -- -fblocks -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -fblocks -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: false}}" -- -fblocks -DGUARD_DECLARED -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -fblocks -DGUARD_DECLARED -I %S/Inputs

// In a class declared DMibKeepsContentWithin, and in the closure of a guard: an address that is made one to void to compare it hands nothing on. W: reported; C: clean.
#include "malterlib-scope-guard.h"
extern bool g_b; extern int g_n; extern void *g_pV; extern unsigned long g_u; void fg_V(void const *_p); void fg_B(bool _b); extern void *g_apV[4];
struct DMibKeepsContentWithin CS { void *m_p; void const *m_pC; CS *m_pN; int m_n; bool m_b; char *m_pB; int m_a[4];
	void c00() { g_b = m_p == this; } // C
	void c01() { m_b = m_p == this; } // C
	void c02() { g_b = m_pN == this; } // C its own type
	bool c03() const { return m_pC == this; } // C
	void c04() { if (m_p == this) m_n = 1; } // C
	void c05() { bool b = m_p == (void *)this; g_b = b; } // C
	void c06() { g_b = m_p == g_pV; } // C
	void c07() { g_b = &m_n == nullptr; } // C
	void c08() { while (m_p != &m_n) m_n = 1; } // C a part's address
	void c09() { fg_B(m_p == this); } // C the answer is given
	void c10() { if ((void *)this) m_n = 1; } // C a test
	void c11() { g_n = (char *)this == m_pB ? 1 : 2; } // C to characters
	void c12() { g_b = m_pC == (void const *)(char const *)&m_a[1]; } // C two conversions
	void c13() { g_b = !(m_p == this) && (m_p != &m_n || m_pB == nullptr); } // C
	bool c14(CS const &_o) const { return (void const *)&_o == (void const *)this; } // C
	void w00() { g_pV = this; } // W stored
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'CS' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'w00' that, or an address of the object, is put here where it isn't followed; keep it in the object, or only run it there
	void w01() { void *p = this; g_pV = p; } // W by a local
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'CS' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'w01' that, or an address of the object, is put here where it isn't followed; keep it in the object, or only run it there
// CHECK-MESSAGES: :[[@LINE-2]]:38: warning: 'CS' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'w01' that, or an address of the object, is kept here in 'g_pV', which never ends; keep it in the object, or only run it there
	void w02() { fg_V(this); } // W given
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'CS' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'w02' that, or an address of the object, is put here where it isn't followed; keep it in the object, or only run it there
	void *w03() { return this; } // W returned
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'CS' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'w03' that, or an address of the object, is put here where it isn't followed; keep it in the object, or only run it there
	void w04() { if ((g_pV = this) == m_p) m_n = 1; } // W stored, then compared
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'CS' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'w04' that, or an address of the object, is put here where it isn't followed; keep it in the object, or only run it there
	void w05() { g_u = (unsigned long)this; } // W a number
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'CS' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'w05' that, or an address of the object, is put here where it isn't followed; keep it in the object, or only run it there
	void w06() { g_b = (unsigned long)this == g_u; } // W known: compared as a number
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'CS' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'w06' that, or an address of the object, is put here where it isn't followed; keep it in the object, or only run it there
	void w07() { *(int *)(void *)m_a = 1; } // W written through
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'CS' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'w07' that, or an address of the object, is put here where it isn't followed; keep it in the object, or only run it there
// CHECK-MESSAGES: :[[@LINE-2]]:31: warning: 'CS' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'w07' that, or an address of the object, is put here where it isn't followed; keep it in the object, or only run it there
	void w08() { g_pV = *(void **)(void *)this; } // W read through
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'CS' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'w08' that, or an address of the object, is kept here in 'g_pV', which never ends; keep it in the object, or only run it there
// CHECK-MESSAGES: :[[@LINE-2]]:23: warning: 'CS' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'w08' that, or an address of the object, is put here where it isn't followed; keep it in the object, or only run it there
// CHECK-MESSAGES: :[[@LINE-3]]:40: warning: 'CS' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'w08' that, or an address of the object, is put here where it isn't followed; keep it in the object, or only run it there
	void w09(bool _b) { g_pV = _b ? this : m_p; } // W by a conditional
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'CS' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'w09' that, or an address of the object, is kept here in 'g_pV', which never ends; keep it in the object, or only run it there
// CHECK-MESSAGES: :[[@LINE-2]]:34: warning: 'CS' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'w09' that, or an address of the object, is put here where it isn't followed; keep it in the object, or only run it there
	void w10() { void *p; if ((p = this) == m_p) g_pV = p; } // W kept, compared and given
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'CS' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'w10' that, or an address of the object, is put here where it isn't followed; keep it in the object, or only run it there
// CHECK-MESSAGES: :[[@LINE-2]]:54: warning: 'CS' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'w10' that, or an address of the object, is kept here in 'g_pV', which never ends; keep it in the object, or only run it there
	void w11() { throw (void *)this; } // W thrown
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'CS' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'w11' that, or an address of the object, is thrown here; keep it in the object, or only run it there
// CHECK-MESSAGES: :[[@LINE-2]]:29: warning: 'CS' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'w11' that, or an address of the object, is put here where it isn't followed; keep it in the object, or only run it there
	void w12() { (g_b = (void *)this == m_p), g_pV = this; } // W compared, and stored
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'CS' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'w12' that, or an address of the object, is put here where it isn't followed; keep it in the object, or only run it there
	void w13() { g_apV[(void *)this == m_p] = this; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'CS' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'w13' that, or an address of the object, is put here where it isn't followed; keep it in the object, or only run it there
	void w14() { g_b = (void *)(m_pN = this) == m_p; } // C it goes into the object
	void w15() { g_n = *(char *)this == *m_pB; } // W known: what is there, compared
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'CS' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'w15' that, or an address of the object, is put here where it isn't followed; keep it in the object, or only run it there
	void w16() { auto f = [this] { return (void *)this == m_p; }; g_b = f(); } // W known: a closure in the function
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'CS' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'w16' that, or an address of the object, is put here where it isn't followed; keep it in the object, or only run it there
	void w17() { auto &r = *(char *)this; g_b = &r == m_pB; } // W known: bound to a name
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'CS' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'w17' that, or an address of the object, is put here where it isn't followed; keep it in the object, or only run it there
	void w18() { g_b = (void *)const_cast<CS *>(this) < m_p; } // W known: its const taken away first
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'CS' is declared to keep what its objects hold within them (DMibKeepsContentWithin), but in 'w18' that, or an address of the object, is put here where it isn't followed; keep it in the object, or only run it there
};
#define GUARDED(d_N, ...) inline int *d_N(DMibReturnsPart() int *_p) { int *p = _p; auto Guard = NGuard::g_OnScopeExit / [&] { __VA_ARGS__ }; return p; }
GUARDED(g00, g_b = p == g_pV;) // C
GUARDED(g01, if (p != g_pV) g_n = 1;) // C
GUARDED(g02, if ((void *)p) g_n = 1;) // C
GUARDED(g03, g_b = (void const *)p == g_apV[1];) // C
GUARDED(h00, g_pV = p;) // W
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'h00' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
GUARDED(h01, fg_V(p);) // W
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'h01' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
GUARDED(h02, void *pV = p; g_pV = pV;) // W
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'h02' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
GUARDED(h03, g_b = (g_pV = p) == nullptr;) // W
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'h03' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
GUARDED(h04, *(void **)(void *)&p = g_pV;) // W the pointer itself, written through
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'h04' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
GUARDED(h05, g_u = (unsigned long)(void *)p;) // W
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'h05' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
