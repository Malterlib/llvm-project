// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 320 review finding R320-28: tuple-like structured binding of a local by-value object. (lines marked // W must warn, // C must stay clean)
#include "malterlib-actor-phase.h"
struct H { DMibSetInConstructor int m; };
struct Tuple
{
	H h;
	template <unsigned N> H &get() & { return h; }
	template <unsigned N> H &&get() && { return NMib::fg_Move(h); }
};
namespace std
{
	template <class T> struct tuple_size;
	template <unsigned N, class T> struct tuple_element;
	template <> struct tuple_size<Tuple> { static constexpr unsigned value = 1; };
	template <> struct tuple_element<0, Tuple> { using type = H; };
}
void fg_Safe() { auto [x] = Tuple{}; x = H{}; } // C (round 325: the holder rules are removed; the class rule of B; a DMibSetInConstructor member credited only on a fixed path) (intended: x is what get<0>() gives, a reference no declaration vouches for)
void fg_Bad(Tuple &t) { auto &[x] = t; x = H{}; } // C (round 325: the holder rules are removed; the class rule of B; a DMibSetInConstructor member credited only on a fixed path)
