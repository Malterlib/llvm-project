// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// A function declared DMibUnverified whose signature takes const away (a const member function, or a parameter by reference or
// pointer to const, declared to give a part or something reachable, and a result that isn't to const) is declared
// DMibCastsAwayConst too, else reported at its declaration (R19). DMibUnverified switches off the body's verification, not what
// the signature shows.
#include "malterlib-cast-away-const.h"
struct CD { int m_V = 0; };
struct CBox
{
	DMibUnverified DMibCastsAwayConst DMibReturnsPart() CD *f_11() const; // C [9.3.3]
	DMibUnverified DMibReturnsPart() CD const *f_12() const; // C [9.3.3] the result keeps the const
	DMibUnverified DMibReturnsPart() CD *f_13(); // C [9.3.3] no const to take
	DMibUnverified CD *f_14() const; // C [9.3.3] nothing says that the result is of the object
	DMibUnverified DMibReturnsPart() int f_15() const; // C [9.3.3] a number
	CD m_D;
};
DMibUnverified CD *fg_11(DMibCastsAwayConst DMibReturnsPart() CD const *_p); // C [9.3.3]
DMibUnverified CD const *fg_12(DMibReturnsPart() CD const *_p); // C [9.3.3]
DMibUnverified CD *fg_13(DMibReturnsPart() CD *_p); // C [9.3.3]
DMibUnverified CD *fg_14(CD const *_p); // C [9.3.3]
void f_21(CBox const &_Box) { (void)_Box.f_11(); } // W [9.2.1] its callers are judged
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'f_11' is declared DMibCastsAwayConst, so the object it is called on may be changed, but here it is called on what '_Box' refers to, which '{{.*}}
void f_22() { CBox Box; (void)Box.f_11(); } // C [9.2.4]
