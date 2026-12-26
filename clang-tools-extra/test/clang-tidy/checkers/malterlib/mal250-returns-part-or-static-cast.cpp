// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// DMibReturnsPartOrStatic() (R407 (b)): what it gives can be an object with static storage that is const, so a const taken away from it is
// judged as of a function that declares nothing: only DMibReturnsPart() gives the argument's own constness. W: reported; C: clean.
#include "malterlib-actor-phase.h"
struct CS { int m_n; };
inline CS const gc_Empty{};
struct CHold
{
	CS m_s;
	bool m_b;
	DMibReturnsPart() CS const &f_Part() const { return m_s; }
	DMibReturnsPartOrStatic() CS const &f_Either() const { return m_b ? m_s : gc_Empty; }
	DMibReturnsPartOrStatic() CS const &f_Declared() const;
	CS const &f_NoWord() const { return m_b ? m_s : gc_Empty; }
};
CS const &fg_Either(DMibReturnsPartOrStatic() CS const &_s) { return _s.m_n ? _s : gc_Empty; }
void a1() { CHold l; const_cast<CS &>(l.f_Part()).m_n = 1; } // C the local's own
void a2() { CHold l; const_cast<CS &>(l.f_Either()).m_n = 1; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: const is taken away here from what 'f_Either' returns, which isn't declared to be a part of what it is given (DMibReturnsPart){{.*}}
void a3() { CHold l; const_cast<CS &>(l.f_Declared()).m_n = 1; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: const is taken away here from what 'f_Declared' returns, which isn't declared to be a part of what it is given (DMibReturnsPart){{.*}}
void a4() { CHold l; const_cast<CS &>(l.f_NoWord()).m_n = 1; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: const is taken away here from what 'f_NoWord' returns, which isn't declared to be a part of what it is given (DMibReturnsPart){{.*}}
void a5() { CS l; const_cast<CS &>(fg_Either(l)).m_n = 1; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: const is taken away here from what 'fg_Either' returns, which isn't declared to be a part of what it is given (DMibReturnsPart){{.*}}
void a6() { const_cast<CS &>(gc_Empty).m_n = 1; } // W written directly
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: const is taken away here from 'gc_Empty', which is declared const{{.*}}
