// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: false}}" -- -fblocks -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -fblocks -I %S/Inputs

// Reported although right (known): an object with static storage whose class holds a pointer that could lead to its own type, given to a function that gives a part of it: what the pointer leads to is no part, so what comes back is the object or in it. W: reported; C: clean.
#include "malterlib-actor-phase.h"
#define PART DMibReturnsPart()
#define WORD DMibReturnsPartOrStatic()
struct CNode { int m_n; CNode *m_pN; }; struct CBytes { int m_n; void *m_p; }; struct CPlain { int m_n; int *m_p; }; extern CNode g_Node; extern CBytes g_Bytes; extern CPlain g_Plain; CNode &fg_E(WORD CNode &_c); CNode &fg_Part(PART CNode &_c); CBytes &fg_E(WORD CBytes &_c); CPlain &fg_E(WORD CPlain &_c); CNode &fg_Two(WORD CNode &_a, PART CNode &_b);
struct CO { int m_i;
	WORD CNode &k00() { return fg_E(g_Node); } // W right (known)
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'k00' is declared to return a part of what it is given, or an object with static storage (DMibReturnsPartOrStatic), but what it returns here may be neither; return only null, what it names (the parame{{.*}}
	WORD CBytes &k01() { return fg_E(g_Bytes); } // W right (known): a pointer to void
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'k01' is declared to return a part of what it is given, or an object with static storage (DMibReturnsPartOrStatic), but what it returns here may be neither; return only null, what it names (the parame{{.*}}
	WORD CNode &k02() { return fg_Part(g_Node); } // W right (known): the caller needn't give a part of its own object
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'k02' is declared to return a part of what it is given, or an object with static storage (DMibReturnsPartOrStatic), but what it returns here may be neither; return only null, what it names (the parame{{.*}}
	WORD CPlain &c00() { return fg_E(g_Plain); } // C the pointer can't lead to such an object
	WORD CNode &c01() { return g_Node; } // C the object itself
	WORD CNode &w00() { return *g_Node.m_pN; } // W what the pointer leads to
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'w00' is declared to return a part of what it is given, or an object with static storage (DMibReturnsPartOrStatic), but what it returns here may be neither; return only null, what it names (the parame{{.*}}
	WORD CNode &w01() { return fg_E(*g_Node.m_pN); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'w01' is declared to return a part of what it is given, or an object with static storage (DMibReturnsPartOrStatic), but what it returns here may be neither; return only null, what it names (the parame{{.*}}
	WORD CNode &w02(CNode &_o) { return fg_Two(g_Node, _o); } // W another source of the callee's
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'w02' is declared to return a part of what it is given, or an object with static storage (DMibReturnsPartOrStatic), but what it returns here may be neither; return only null, what it names (the parame{{.*}}
	PART CNode &w03() { return fg_E(g_Node); } // W static storage is no part
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'w03' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on{{.*}}
};
