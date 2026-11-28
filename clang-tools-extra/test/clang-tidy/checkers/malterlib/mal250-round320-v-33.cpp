// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', NodeStableContainers: 'CVec'}}" -- -I %S/Inputs
// CVec is declared a node-stable container: a const twin is allowed only on a declared owner (round 324).

// Round 320 review finding R320-33: deduced by-value pointer that is only read. (lines marked // W must warn, // C must stay clean)
#include "malterlib-actor-phase.h"
struct CVec { int *begin(); int const *begin() const; };
template <class It> int fg_Read(It p) { return *p; }
struct CA : CActor
{
	int f_A() { return fg_Read(&m_N); } // W (int * given to an unannotated parameter; write &m_N as int const *)
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'm_N' is declared to change only while its object is made (D{{.*}}
	int f_B() { return fg_Read(mp_B.begin()); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'mp_B' is declared to change only while its object is made ({{.*}}
	int f_C() { return fg_Read(static_cast<int const *>(&m_N)); } // C
	DMibSetInConstructor int m_N = 0;
	DMibSetInConstructor CVec mp_B;
};
