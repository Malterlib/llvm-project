// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml'}}" -- -I %S/../Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/../Inputs

// A changeable view of an annotated slot that is loaded or made const in the same expression is used up where it is formed,
// through a conditional too, each arm by itself (N13).
#include "malterlib-actor-phase.h"
struct CD { int m_V = 0; };
inline constexpr CD gc_D;
DMibStaticStorage inline CD const *g_pA = nullptr;
DMibStaticStorage inline CD const *g_pB = nullptr;
void fg_Need(DMibStaticStorage CD const *_p);
void fg_Look(CD const *const &_rp);
void fg_Change(CD const *&_rp);
void f_1(bool _b) { CD const *const &r = *(_b ? &g_pA : &g_pA); (void)r; } // C [6.1.8] made const
void f_2(bool _b) { CD const *const &r = *(_b ? &g_pA : &g_pB); (void)r; } // C [6.1.8] of two slots
void f_5(bool _b) { fg_Look(*(_b ? &g_pA : &g_pB)); } // C [6.1.8] given by reference to const
