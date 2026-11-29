// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', NodeStableContainers: 'CPriv;CPub'}}" -- -I %S/Inputs
// CPriv, CPub are declared a node-stable container: a const twin is allowed only on a declared owner (round 324).

// Round 319 review finding P1-30 (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
struct CA;
struct CPriv
{
	int f_Get() { return m_N; }
	friend struct CA;
private:
	int f_Get() const { return m_N; }
	int m_N = 0;
};
struct CPub
{
	int f_Get() { return m_N; }
	int f_Get() const { return m_N; }
	int m_N = 0;
};
struct CA : CActor
{
	int f_Read()
	{
		return mp_Priv.f_Get(); // W (audit of the differential) private twin callable by friend
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: 'mp_Priv' is declared to change only while its object is made (DMibSetInConstructor), but {{.*}}
	}
	int f_ReadPub()
	{
		return mp_Pub.f_Get(); // W (audit of the differential) control
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: 'mp_Pub' is declared to change only while its object is made (DMibSetInConstructor), but i{{.*}}
	}
	DMibSetInConstructor CPriv mp_Priv;
	DMibSetInConstructor CPub mp_Pub;
};
