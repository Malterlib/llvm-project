// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// A pointer to one character type converted to a pointer to another character type of the SAME size (wchar_t, char16_t,
// char32_t, the one byte characters, and the unsigned integers of that size) reads the same elements as the other type: it keeps
// the object and the address (castKeepsObject, ownBytes), as the verification of DMibReturnsPart has it for a template
// instantiated with `wchar_t` that converts to its `ch32` overload (p57). A pointer to a type of ANOTHER size, a signed integer,
// a class or a float isn't the same elements. W: reported, C: clean.
#include "malterlib-actor-phase.h"
using ch32 = char32_t;
ch32 const *fg_Iterator(DMibReturnsPart() ch32 const *_pString);
ch32 const *fg_Wide(DMibReturnsPart() wchar_t const *_pString) { return fg_Iterator((ch32 const *)_pString); } // C wchar_t is as wide as ch32
ch32 const *fg_Unsigned(DMibReturnsPart() unsigned int const *_pString) { return fg_Iterator((ch32 const *)_pString); } // C an unsigned integer as wide as ch32
ch32 const *fg_Sixteen(DMibReturnsPart() char16_t const *_pString) { return fg_Iterator((ch32 const *)_pString); } // W: another size
// CHECK-MESSAGES: :[[@LINE-1]]:77: warning: 'fg_Sixteen' is declared to return a part of what it is given (DMibReturnsPart), but {{.*}}
ch32 const *fg_Float(DMibReturnsPart() float const *_pString) { return fg_Iterator((ch32 const *)_pString); } // W: not characters
// CHECK-MESSAGES: :[[@LINE-1]]:72: warning: 'fg_Float' is declared to return a part of what it is given (DMibReturnsPart), but wh{{.*}}
ch32 const *fg_Signed(DMibReturnsPart() int const *_pString) { return fg_Iterator((ch32 const *)_pString); } // W: a signed integer
// CHECK-MESSAGES: :[[@LINE-1]]:71: warning: 'fg_Signed' is declared to return a part of what it is given (DMibReturnsPart), but w{{.*}}
template <typename tf_CChar>
ch32 const *fg_Template(DMibReturnsPart() tf_CChar const *_pString) { return fg_Iterator((ch32 const *)_pString); } // C when instantiated with wchar_t
template ch32 const *fg_Template<wchar_t>(wchar_t const *_pString);
