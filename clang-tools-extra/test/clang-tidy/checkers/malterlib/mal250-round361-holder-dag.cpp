// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 361, the bounds of every recursive walk: the holder report's
// memberwise walk tells each class once (4^13 paths here), and what it
// changes is reported once (lines marked // W
// must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
struct S0 { DMibSetInConstructor NMib::NContainer::TCVector<int> m_V; int m_X = 0; };
struct S1 { S0 m_a, m_b, m_c, m_d; };
struct S2 { S1 m_a, m_b, m_c, m_d; };
struct S3 { S2 m_a, m_b, m_c, m_d; };
struct S4 { S3 m_a, m_b, m_c, m_d; };
struct S5 { S4 m_a, m_b, m_c, m_d; };
struct S6 { S5 m_a, m_b, m_c, m_d; };
struct S7 { S6 m_a, m_b, m_c, m_d; };
struct S8 { S7 m_a, m_b, m_c, m_d; };
struct S9 { S8 m_a, m_b, m_c, m_d; };
struct S10 { S9 m_a, m_b, m_c, m_d; };
struct S11 { S10 m_a, m_b, m_c, m_d; };
struct S12 { S11 m_a, m_b, m_c, m_d; };
struct S13 { S12 m_a, m_b, m_c, m_d; };
struct CA : CActor
{
	void f_Replace() { mp_S = mp_Other; } // W: what holds m_V is replaced (14 s in 69332a8f6a53, 0.05 s now)
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'm_V' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_Read() { S13 const &r = mp_S; (void)r.m_a.m_b.m_c.m_d.m_a.m_b.m_c.m_d.m_a.m_b.m_c.m_d.m_a.m_X; } // C
	S13 mp_S;
	S13 mp_Other;
};
