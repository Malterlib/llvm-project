// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Engine audit, lost lines 340 p8:9-13: the function uses an array
// designator, isn't analysed, and refers to the annotated member only in
// braces: it gets the "not analysed" warning (CONTRACTS.md §5.14).
#include "malterlib-actor-phase.h"
struct CDesc { int m_Value = 0; };
inline constexpr CDesc gc_Desc{1};
struct COp { DMibStaticStorage CDesc const *m_p = nullptr; int m_X = 0; };
struct COuter { COp m_Op; int m_Z = 0; };
void fg_Probe()
{
	CDesc Local;
	COuter O{.m_Op.m_p = &Local}; // W
	COp Ops[2] = {[1].m_p = &Local}; // W
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'fg_Probe' is not analysed by the malterlib checks because it uses a designated initializer of an array element; no{{.*}}
	COp Op = {.m_p = &Local}; // W
	COp const &rOp = {&Local}; // W
	auto Lambda = [Op2 = COp{&Local}] {}; // W
	(void)O; (void)Ops; (void)Op; (void)rOp; (void)Lambda;
}
