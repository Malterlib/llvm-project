// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 320 review finding R320-27: swap verification independent of declaration order. (lines marked // W must warn, // C must stay clean)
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
struct A
{
	DMibSetInConstructor int m_Fixed;
	A &operator = (const A &) = default;
	A &operator = (A &) { return *this; }
};
struct B
{
	DMibSetInConstructor int m_Fixed;
	B &operator = (B &) { return *this; }
	B &operator = (const B &) = default;
};
void fg_A(A &a, A &b) { std::swap(a, b); } // C (round 325: the holder rules are removed; the class rule of B; a DMibSetInConstructor member credited only on a fixed path)
void fg_B(B &a, B &b) { std::swap(a, b); } // C (round 325: the holder rules are removed; the class rule of B; a DMibSetInConstructor member credited only on a fixed path)
