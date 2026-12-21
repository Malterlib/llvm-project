// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml', malterlib-cast-away-const.Enabled: true}}" -- -I %S/../Inputs

// A const view that a closure in place takes the const from is the same site as the direct form: its parameters are what each
// call gives, its captures the variables (R39, R58 (c)).
#include "malterlib-cast-away-const.h"
struct CD { int m_V = 0; };
void f_11() { CD Local; [](CD const &_d) { const_cast<CD &>(_d).m_V = 1; }(Local); } // C [9.2.4] held without const
void f_12() { CD Local; CD const &r = Local; auto f = [&] { const_cast<CD &>(r).m_V = 1; }; f(); } // C [9.2.4]
void f_13(DMibCastsAwayConst CD const &_r) { [](CD const &_d) { const_cast<CD &>(_d).m_V = 1; }(_r); } // C [9.2.4] declared
