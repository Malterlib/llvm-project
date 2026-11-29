// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 320 review finding R320-26: std::ranges::swap with a deleted ADL swap falls back to move + assign. (lines marked // W must warn, // C must stay clean)
namespace std
{
	template <class T> T &&move(T &_Value);
	template <class T> void swap(T &_Left, T &_Right) { T Temp(std::move(_Left)); _Left = std::move(_Right); _Right = std::move(Temp); }
	namespace ranges
	{
		struct CSwap { template <class T> void operator () (T &_Left, T &_Right) const; };
		inline constexpr CSwap swap{};
	}
}
#include "malterlib-actor-phase.h"
namespace N { struct H { DMibSetInConstructor int m_Fixed; }; void swap(H &, H &) = delete; }
namespace M { struct H { DMibSetInConstructor int m_Fixed; }; }
namespace F
{
	struct H
	{
		DMibSetInConstructor int m_Fixed;
		int m_Flexible;
		friend void swap(H &a, H &b) { int n = a.m_Flexible; a.m_Flexible = b.m_Flexible; b.m_Flexible = n; }
	};
}
void fg_Missed(N::H &a, N::H &b) { std::ranges::swap(a, b); } // W (audit of the differential) (restored after the audit of the differential)
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'm_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but {{.*}}
void fg_Control(M::H &a, M::H &b) { std::ranges::swap(a, b); } // W (audit of the differential) (restored after the audit of the differential)
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'm_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but {{.*}}
void fg_Valid(F::H &a, F::H &b) { std::ranges::swap(a, b); } // C (audit of the differential: std::ranges::swap calls the class's own swap) (round 321 rewrite: A7: std::ranges::swap is a recognised helper)
