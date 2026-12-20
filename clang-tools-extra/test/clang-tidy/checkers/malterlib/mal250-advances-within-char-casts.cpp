// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// A DMibAdvancesWithin cursor read through another character type, advanced and stored back with the cast back, is a
// value within what it held: a cast between pointers to character types (char, signed char, unsigned char, char8_t,
// std::byte) keeps the object and the address, as the verification of DMibReturnsPart has it (castKeepsObject, the one
// place). Another pointer stored, a cast to another type's bytes and back, and a cast through an integer are not.
// W: reported, C: clean.
#include "malterlib-actor-phase.h"
namespace std { enum class byte : unsigned char {}; }
void fg_Skip(DMibAdvancesWithin char const *&o_pCursor);
void fa1(DMibAdvancesWithin char const *&_pParse) { auto *pParse = (unsigned char const *)_pParse; while (*pParse) ++pParse; _pParse = (char const *)pParse; } // C
void fa2(DMibAdvancesWithin char const *&_pParse) { auto *pParse = (signed char const *)_pParse; while (*pParse) ++pParse; _pParse = (char const *)pParse; } // C
void fa3(DMibAdvancesWithin char const *&_pParse) { auto *pParse = reinterpret_cast<char8_t const *>(_pParse); while (*pParse) ++pParse; _pParse = reinterpret_cast<char const *>(pParse); } // C
void fa4(DMibAdvancesWithin char const *&_pParse) { auto *pParse = reinterpret_cast<std::byte const *>(_pParse); while (*pParse != std::byte{}) ++pParse; _pParse = reinterpret_cast<char const *>(pParse); } // C
template <typename tf_CChar, typename tf_CUnsigned>
void fa5(DMibAdvancesWithin tf_CChar const *&_pParse) { auto *pParse = (tf_CUnsigned const *)_pParse; while (*pParse) ++pParse; _pParse = (tf_CChar const *)pParse; } // C
template void fa5<char, unsigned char>(char const *&_pParse);
void fb1(DMibAdvancesWithin char const *&_pParse, char const *_pOther) { char const *pParse = _pOther; fg_Skip(pParse); _pParse = pParse; } // W: another pointer stored
// CHECK-MESSAGES: :[[@LINE-1]]:131: warning: '_pParse' is declared DMibAdvancesWithin, but what is stored into it here may not be within what it held when 'fb1' was called{{.*}}
void fb2(DMibAdvancesWithin char const *&_pParse) { auto *pParse = (int const *)_pParse; ++pParse; _pParse = (char const *)pParse; } // W: another type's bytes and back
// CHECK-MESSAGES: :[[@LINE-1]]:110: warning: '_pParse' is declared DMibAdvancesWithin, but what is stored into it here may not be within what it held when 'fb2' was called{{.*}}
void fb3(DMibAdvancesWithin char const *&_pParse) { auto Address = (unsigned long)_pParse; _pParse = (char const *)(Address + 1); } // W: through an integer
// CHECK-MESSAGES: :[[@LINE-1]]:102: warning: '_pParse' is declared DMibAdvancesWithin, but what is stored into it here may not be within what it held when 'fb3' was called{{.*}}
void fb4(DMibAdvancesWithin wchar_t const *&_pParse) { auto *pParse = (unsigned short const *)_pParse; ++pParse; _pParse = (wchar_t const *)pParse; } // W: wchar_t is not a one byte character type
// CHECK-MESSAGES: :[[@LINE-1]]:124: warning: '_pParse' is declared DMibAdvancesWithin, but what is stored into it here may not be within what it held when 'fb4' was called{{.*}}
void fb5(DMibAdvancesWithin char16_t const *&_pParse) { auto *pParse = (unsigned short const *)_pParse; ++pParse; _pParse = (char16_t const *)pParse; } // W: char16_t is not a one byte character type
// CHECK-MESSAGES: :[[@LINE-1]]:125: warning: '_pParse' is declared DMibAdvancesWithin, but what is stored into it here may not be within what it held when 'fb5' was called{{.*}}
