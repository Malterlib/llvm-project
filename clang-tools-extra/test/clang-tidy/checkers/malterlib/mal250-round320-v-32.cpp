// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 320 review finding R320-32: explicit template argument taken as deduced. (lines marked // W must warn, // C must stay clean)
#include "malterlib-actor-phase.h"
template <class T> int fg_Relay(T &&t) { return t; }
template <class T> struct TCRelay { static int fs_Read(T &&t) { return t; } };
struct CA : CActor
{
	int f_A() { return fg_Relay<int &>(m_N); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'm_N' is declared to change only while its object is made (D{{.*}}
	int f_B() { return TCRelay<int &>::fs_Read(m_N); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'm_N' is declared to change only while its object is made (D{{.*}}
	int f_C() { return fg_Relay(m_N); } // W (deduced forwarding parameter: by declaration int &)
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'm_N' is declared to change only while its object is made (D{{.*}}
	DMibSetInConstructor int m_N = 0;
};
