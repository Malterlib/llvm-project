// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// An exception caught by value is a local of its handler; the exception object a reference is caught to ends with its last
// handler: a view of it kept beyond is reported (R56, B10).
#include "malterlib-actor-phase.h"
struct CD { int m_V = 0; int m_a[2] = {}; };
inline CD const *g_p = nullptr;
inline int const *g_pInt = nullptr;
void fg_May();
int fg_Use(CD const *_p);
void f_1() { try { fg_May(); } catch (CD const &_E) { fg_Use(&_E); } } // C [7.5.9] within the handler
void f_2() { int n = 0; try { fg_May(); } catch (CD const &_E) { n = _E.m_V; } (void)n; } // C [7.2.5] a copy
