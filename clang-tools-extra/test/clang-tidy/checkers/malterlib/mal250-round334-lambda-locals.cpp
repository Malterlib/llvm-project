// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 334, static-storage finding 3 and thread-local finding 3 in lists A,
// B and E: a local of a lambda's own body is judged in that body; a
// reference to plain data by its initializer (lines marked // W must warn,
// // C must stay clean).
#include "malterlib-actor-phase.h"
struct CDesc { int m_Value = 0; CDesc *m_pNext = nullptr; };
inline CDesc g_Desc;
void fg_Need(DMibStaticStorage CDesc const *_p);
void fg_NeedRef(DMibStaticStorage CDesc const &_Desc);
void fg_Lambdas()
{
	[] { CDesc const *p = &g_Desc; fg_Need(p); }(); // C (reported by 026fb01c1dce)
	auto fKept = [] { CDesc const *p = &g_Desc; fg_Need(p); }; // C (reported by 026fb01c1dce)
	fKept();
	[] { DMibStaticStorage CDesc *p = &g_Desc; CDesc &r = *p; fg_NeedRef(r); }(); // C a reference to plain data, by its initializer
}
CDesc &fg_Part(DMibReturnsPart() CDesc &_Desc)
{
	return [&]() -> CDesc & { CDesc *p = &_Desc; return *p; }(); // W a lambda's result is a boundary
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'fg_Part' is declared to return a part of what it is given (DMibReturnsPart), but what it {{.*}}
}
CDesc &fg_PartRef(DMibReturnsPart() CDesc *_pDesc)
{
	CDesc &r = *_pDesc;
	return r; // C (reported by 026fb01c1dce)
}
namespace NR334 { template <typename T> struct TCVector { T &operator [] (int); T const &operator [] (int) const; }; }
struct CApp : CPhaseActor
{
	void f_Change()
	{
		[this] { int *p = &mp_Fixed[0]; *p = 1; }(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'mp_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but{{.*}}
	}
	DMibSetInConstructor NR334::TCVector<int> mp_Fixed;
};
