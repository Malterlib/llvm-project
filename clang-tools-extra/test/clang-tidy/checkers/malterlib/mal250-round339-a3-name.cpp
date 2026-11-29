// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 339, stable-members finding 1: list A3 uses no class name: a
// non-const call with a const twin is a read only on M or a part of it whose
// class is a declared owner (lines marked // W must warn, // C must stay
// clean).
#include "malterlib-actor-phase.h"
struct CLazyIteratorCache
{
	int &f_Get();
	int const &f_Get() const;
	int m_aCache[4];
};
struct CLazyCache
{
	int &f_Get();
	int const &f_Get() const;
	int m_aCache[4];
};
struct CApp : CActor
{
	void f_Fill()
	{
		(void)m_Iter.f_Get(); // W (not reported by 0303f031ecec)
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'm_Iter' is declared to change only while its object is made (DMibSetInConstructor), but i{{.*}}
		(void)m_Cache.f_Get(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'm_Cache' is declared to change only while its object is made (DMibSetInConstructor), but {{.*}}
		(void)m_Map.f_FindEqual(1); // C a declared owner
	}
	DMibSetInConstructor CLazyIteratorCache m_Iter;
	DMibSetInConstructor CLazyCache m_Cache;
	DMibSetInConstructor TCMap<int, int> m_Map;
};
