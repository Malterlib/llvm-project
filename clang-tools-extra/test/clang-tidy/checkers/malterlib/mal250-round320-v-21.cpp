// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 320 review finding R320-21: classify by the const twin's result, not the non-const overload's. (lines marked // W must warn, // C must stay clean)
namespace NBits
{
	// Like std::bitset: a writable proxy, a value of the const one.
	struct CBitset
	{
		struct CReference
		{
			bool operator ~ () const;
			operator bool () const;
			CReference &flip();
			unsigned *m_pWord;
		};
		CReference operator [] (unsigned _iBit);
		bool operator [] (unsigned _iBit) const;
		unsigned m_Word = 0;
	};
}
#include "malterlib-actor-phase.h"
struct COwner { int *f_Data(); int *f_Data() const; };
struct CA : CActor
{
	bool f_Proxy() { return ~mp_Bits[0]; } // W (round 324: a const twin is allowed only on a declared owner)
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'mp_Bits' is declared to change only while its object is mad{{.*}}
	bool f_ProxyConst() const { return ~mp_Bits[0]; } // C
	void f_Flip() { mp_Bits[0].flip(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'mp_Bits' is declared to change only while its object is mad{{.*}}
	void f_Shallow() { *mp_Owner.f_Data() = 3; } // W (round 321 rewrite: A3: a pointer result of a non-const call is a view)
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'mp_Owner' is declared to change only while its object is ma{{.*}}
	DMibSetInConstructor NBits::CBitset mp_Bits;
	DMibSetInConstructor COwner mp_Owner;
};
