// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 320 review finding R320-24: copy and move assignment kept apart. (lines marked // W must warn, // C must stay clean)
#include "malterlib-actor-phase.h"
struct CMixed
{
	DMibSetInConstructor int m_Fixed;
	CMixed &operator = (CMixed const &) { return *this; }
	CMixed &operator = (CMixed &&) = default;
};
struct COuter { CMixed m_M; };
void fg_Valid(COuter &x, COuter const &y) { x = y; } // C (round 325: the holder rules are removed; the class rule of B; a DMibSetInConstructor member credited only on a fixed path) (round 321 rewrite: A7: a defaulted assignment, the list does not look into the subobject operation)
void fg_Invalid(COuter &x, COuter &&y) { x = static_cast<COuter &&>(y); } // C (round 325: the holder rules are removed; the class rule of B; a DMibSetInConstructor member credited only on a fixed path)
