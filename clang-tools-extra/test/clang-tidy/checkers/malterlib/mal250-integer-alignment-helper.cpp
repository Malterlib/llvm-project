// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// An integer made from a pointer and given to a function declared to give back what a parameter is (DMibForwardsArgument,
// DMibReturnsPart: an alignment helper) is that pointer, as `& ~(Alignment - 1)` written out is: a pointer made from the
// result is judged by the pointer the integer was made from. A function that isn't declared so gives an integer nobody can
// say a pointer is made from. W: reported, C: clean.
#include "malterlib-cast-away-const.h"
#include "malterlib-concurrency.h"
typedef unsigned long umint;
typedef unsigned char uint8;
struct CLink { int m_V; };
template <typename t_CType> DMibForwardsArgument t_CType fg_AlignDown(DMibForwardsArgument t_CType _Value, umint _Alignment);
template <typename t_CType> t_CType fg_AlignUndeclared(t_CType _Value, umint _Alignment);
uint8 *fg_Written(CLink *_pAlloc, umint _SlabSize) { return (uint8 *)((umint)_pAlloc & ~(_SlabSize - 1)); } // C: written out
uint8 *fg_Helper(CLink *_pAlloc, umint _SlabSize) { return (uint8 *)fg_AlignDown((umint)_pAlloc, _SlabSize) + _SlabSize; } // C: the helper's result is that pointer
uint8 *fg_HelperConst(CLink const *_pAlloc, umint _SlabSize) { return (uint8 *)fg_AlignDown((umint)_pAlloc, _SlabSize); } // W: const taken away from what the integer was made from
// CHECK-MESSAGES: :[[@LINE-1]]:71: warning: const is taken away here from what '_pAlloc' points to, which its callers may give as{{.*}}
uint8 *fg_Undeclared(CLink *_pAlloc, umint _SlabSize) { return (uint8 *)fg_AlignUndeclared((umint)_pAlloc, _SlabSize); } // W: not declared to give back its argument
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: a pointer to non-const is made here from 'fg_AlignUndeclared', an integer that isn't {{.*}}
