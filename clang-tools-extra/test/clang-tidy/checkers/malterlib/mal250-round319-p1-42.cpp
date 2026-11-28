// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 319 review finding P1-42 (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
struct CProxy
{
	int *m_pValue;
	void f_Set(int _V) const { *m_pValue = _V; }
	CProxy &operator = (bool _V) { *m_pValue = _V; return *this; }
};
struct CBits
{
	CProxy operator [] (int _I) { return CProxy{&m_N}; }
	bool operator [] (int _I) const { return m_N; }
	int m_N = 0;
};
void fg_Modify(CProxy _Proxy) { *_Proxy.m_pValue = 1; }
struct CA : CActor
{
	void f_ByValue()
	{
		fg_Modify(mp_Bits[0]); // W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'mp_Bits' is declared to change only while its object is mad{{.*}}
	}
	void f_ConstSet()
	{
		mp_Bits[0].f_Set(7); // W (round 324: a const twin is allowed only on a declared owner) (round 321 rewrite: A5: a const member function of a handle is a read)
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Bits' is declared to change only while its object is mad{{.*}}
	}
	void f_Assign()
	{
		mp_Bits[0] = true; // W control
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Bits' is declared to change only while its object is mad{{.*}}
	}
	bool f_Read()
	{
		return mp_Bits[0].m_pValue != nullptr; // W (round 321 rewrite: A5: a data member of a handle is not a listed use)
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: 'mp_Bits' is declared to change only while its object is mad{{.*}}
	}
	DMibSetInConstructor CBits mp_Bits;
};
