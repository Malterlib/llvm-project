// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -fblocks -I %S/Inputs

// A temporary of a default argument, of a call that is written in the range of a loop: it lives to the loop's end, longer than the
// parameter it is made for (R399's note; the shape of a default argument in the framework's Repository.cpp). W: reported; C: clean.
#include "malterlib-actor-phase.h"
#define PART DMibReturnsPart()
#define KEEPS DMibKeepsArgument
struct CText { CText(); CText(char const *_p); ~CText(); PART char const *f_GetStr() const; char *m_p; };
struct CMap { CMap(); ~CMap(); int *m_p; }; struct CVec { CVec(); ~CVec(); PART int *begin(); PART int *end(); PART int const *begin() const; PART int const *end() const; int *m_p; };
inline int g_n; inline int const *g_pi; inline CMap const *g_pm; CMap const *fg_KeepG(KEEPS CMap const *_p); struct CHold { CMap const *m_p; CHold(KEEPS CMap const &_m); };
CVec fg_Make(CMap const &_Map = {}); CVec fg_MakeV(int _n, CMap const &_Map = CMap()); CVec fg_MakeP(CMap const *_p = &static_cast<CMap const &>(CMap())); CVec fg_MakeT(char const *_p = CText("a").f_GetStr()); CVec fg_MakeH(CHold _h = CHold(CMap())); CVec const &fg_Part(PART CVec const &_v = {});
int a01() { int n = 0; for (auto &v : fg_Make()) n += v; return n; } // C
int a02() { return *fg_Make().begin(); } // C no loop
int a03() { int n = 0; for (auto &v : fg_MakeV(1)) n += v; return n; } // C
int a04() { auto f = [](CMap const &_Map = {}) { return CVec(); }; int n = 0; for (auto &v : f()) n += v; return n; } // C a closure
int a05() { int n = 0; for (auto &v : fg_MakeP()) n += v; for (auto &v : fg_MakeT()) n += v; for (auto &v : fg_MakeH()) n += v; return n; } // C by pointer, a part, held by the parameter
int a06() { int n = 0; for (auto &v : fg_Make()) for (auto &w : fg_Make()) n += v + w; return n; } // C one in another
int a07() { int n = 0; for (auto &v : fg_Part()) n += v; return n; } // C a part of it, which lives to the loop's end
struct CAg { CMap const &m_r = CMap(); int m_n; }; CVec fg_Ag(CAg const &_a); int a08() { int n = 0; for (auto &v : fg_Ag(CAg{.m_n = 1})) n += v; return n; } // C a member's default
// What is wrong still is.
int const *b01() { for (auto &v : fg_Make()) return &v; return nullptr; } // W the range's own temporary, returned from the loop
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: the temporary that a loop goes over ends with the loop, but a view of it is returned here; keep it only in what ends no later, or give what is kept a variable of its own
void b02() { for (auto &v : fg_Make()) g_pi = &v; } // W kept
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: the temporary that a loop goes over ends with the loop, but a view of it is kept here (stored where it can be read after that); keep it only in what e{{.*}}
int b03() { int const *p = nullptr; for (auto &v : fg_Part()) p = &v; return *p; } // W a part of the default's temporary, read after the loop
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: the temporary that a loop goes over ends with the loop, but a view of it is kept here in 'p', which can be read after that; keep it only in what ends {{.*}}
CVec fg_MakeG(CMap const *_p = fg_KeepG(&static_cast<CMap const &>(CMap()))); // W kept beyond by the default itself
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: a temporary made in this function ends with its full expression, but a view of it is kept here (stored where it can be read after that); keep it only {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:41: warning: the temporary that a loop goes over ends with the loop, but a view of it is kept here (stored where it can be read after that); keep it only in what e{{.*}}
int b05() { int n = 0; for (auto &v : fg_MakeG()) n += v; return n; } // C (at the default argument)
CVec fg_MakeC(CMap const *_p = [] { CMap const &r = CMap(); return &r; }()); // W a closure's own, in the default
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: the temporary 'r' is bound to ends with 'r', but a view of it is returned here; keep it only in what ends no later, or give what is kept a variable of its own
int b06() { int n = 0; for (auto &v : fg_MakeC()) n += v; return n; } // C (at the default argument)
