// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// The array behind a std::initializer_list is a temporary of the expression that makes the list, or lives as long as the list
// variable it initializes.
#include <initializer_list>
#include "malterlib-actor-phase.h"
struct CD { int m_V = 0; };
inline CD const *g_p = nullptr;
inline std::initializer_list<CD> g_List;
int fg_Use(CD const &_D);
int fg_UseList(std::initializer_list<CD> _List);
int f_1() { std::initializer_list<CD> List = {CD(), CD()}; return fg_Use(*List.begin()); } // C [7.5.7] as long as the variable
int f_2() { std::initializer_list<CD> List{CD()}; CD const *p = List.begin(); return fg_Use(*p); } // C [7.5.7]
int f_3() { return fg_UseList({CD(), CD()}); } // C [7.5.7] within the full expression
int f_4() { int n = 0; for (CD const &D : {CD(), CD()}) n += D.m_V; return n; } // C [7.5.7] the range's variable
void f_12() { std::initializer_list<CD> List = {CD()}; g_p = List.begin(); } // W [7.5.7] kept beyond the variable
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: 'List' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (s{{.*}}
