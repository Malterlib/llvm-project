// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/../Inputs

// The array behind a std::initializer_list is a temporary of the expression that makes the list, or lives as long as the list
// variable it initializes.
#include <initializer_list>
#include "malterlib-actor-phase.h"
struct CD { int m_V = 0; };
inline CD const *g_p = nullptr;
inline std::initializer_list<CD> g_List;
int fg_Use(CD const &_D);
int fg_UseList(std::initializer_list<CD> _List);
void f_11() { g_p = std::initializer_list<CD>{CD()}.begin(); } // W [7.5.7] the array ends with the expression
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}
std::initializer_list<CD> f_13() { return {CD()}; } // W [7.5.7] returned
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}
std::initializer_list<CD> f_14() { std::initializer_list<CD> List = {CD()}; return List; } // W [7.5.7]
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}
int f_15() { std::initializer_list<CD> List; List = {CD()}; return fg_Use(*List.begin()); } // W [7.5.7] assigned: the array ended with that expression
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}
void f_16() { g_List = {CD()}; } // W [7.5.7]
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}
