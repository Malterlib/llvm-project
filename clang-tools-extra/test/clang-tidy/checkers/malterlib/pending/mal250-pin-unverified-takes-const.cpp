// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml', malterlib-cast-away-const.Enabled: true}}" -- -I %S/../Inputs

// A function declared DMibUnverified whose signature takes const away (a const member function, or a parameter by reference or
// pointer to const, declared to give a part or something reachable, and a result that isn't to const) is declared
// DMibCastsAwayConst too, else reported at its declaration (R19). DMibUnverified switches off the body's verification, not what
// the signature shows.
#include "malterlib-cast-away-const.h"
struct CD { int m_V = 0; };
struct CBox
{
	DMibUnverified DMibReturnsPart() CD *f_1() const; // W [9.3.3]
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}DMibCastsAwayConst{{.*}}
	DMibUnverified DMibReturnsPart() CD &f_2() const; // W [9.3.3]
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}DMibCastsAwayConst{{.*}}
	DMibUnverified DMibReturnsReachable() CD *f_3() const; // W [9.3.3]
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}DMibCastsAwayConst{{.*}}
	CD m_D;
};
DMibUnverified CD *fg_1(DMibReturnsPart() CD const *_p); // W [9.3.3]
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}DMibCastsAwayConst{{.*}}
DMibUnverified CD &fg_2(DMibReturnsPart() CD const &_D); // W [9.3.3]
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}DMibCastsAwayConst{{.*}}
DMibUnverified CD *fg_3(DMibReturnsReachable() CBox const &_Box); // W [9.3.3]
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}DMibCastsAwayConst{{.*}}
