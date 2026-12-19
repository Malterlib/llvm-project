// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// A parameter declared DMibUncheckedAddress (W reported, C clean): the platform layer's explicit conversions between
// integers and addresses. Callers give it any integer (or any pointer, also to const); in the declaring function's own
// body the cast of that parameter is no site. The pointer result is a mutable pointer of unknown origin, as an external
// function's; the integer result is a plain integer that isn't declared, so giving it to an integer declared
// DMibCastsAwayConst, or making a pointer to non-const of it, is still reported. Only an integer or pointer parameter
// may be declared so.
#include "malterlib-actor-phase.h"
#define DMibCastsAwayConst [[clang::annotate("malterlib-casts-away-const")]]
typedef unsigned long umint;
typedef unsigned char uint8;
template <typename tf_CPointer>
tf_CPointer fg_UncheckedAddress(DMibUncheckedAddress umint _Value) noexcept;
template <typename tf_CType>
umint fg_UncheckedInteger(DMibUncheckedAddress tf_CType const volatile *_pValue) noexcept;
template <typename tf_CPointer>
tf_CPointer fg_UncheckedAddress(DMibUncheckedAddress umint _Value) noexcept { return reinterpret_cast<tf_CPointer>(_Value); } // C
template <typename tf_CType>
umint fg_UncheckedInteger(DMibUncheckedAddress tf_CType const volatile *_pValue) noexcept { return reinterpret_cast<umint>(_pValue); } // C
umint fNotDeclared(umint _Value) { return _Value; }
// The same body without the annotation.
template <typename tf_CPointer>
tf_CPointer fg_Address(umint _Value) noexcept { return reinterpret_cast<tf_CPointer>(_Value); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: a pointer to non-const is made here from '_Value', an integer that isn't declared to hold one{{.*}}
// Only the parameter itself: an integer computed from it, or the parameter through a capture, is judged as anywhere.
uint8 *fOffset(DMibUncheckedAddress umint _Value) { return (uint8 *)(_Value + 8); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: a pointer to non-const is made here from '_Value', an integer that isn't declared to hold one{{.*}}
uint8 *fCaptured(DMibUncheckedAddress umint _Value) { return [&] { return (uint8 *)_Value; }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:75: warning: a pointer to non-const is made here from '_Value', an integer that isn't declared to hold one{{.*}}
struct CD { int m_V; };
struct CThread { DMibCastsAwayConst umint m_ID; };
uint8 *f1(DMibCastsAwayConst umint _ID) { return fg_UncheckedAddress<uint8 *>(_ID); } // C
uint8 *f2(umint _ID) { return fg_UncheckedAddress<uint8 *>(_ID) + 16; } // C any integer
CD *f3(CD const *_p) { return fg_UncheckedAddress<CD *>((umint)_p); } // C any integer
umint f4(CD const *_p) { return fg_UncheckedInteger(_p); } // C any pointer, also to const
umint f5(CThread const &_Thread) { return fg_UncheckedInteger(&_Thread.m_ID); } // C
CD *f6(CD const *_p) { return (CD *)fg_UncheckedInteger(_p); } // W a plain integer that isn't declared
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: a pointer to non-const is made here from 'fg_UncheckedInteger', an integer that isn't declared to hold one{{.*}}
DMibCastsAwayConst umint f7(CD const *_p) { return fg_UncheckedInteger(_p); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: a pointer to non-const is made here from 'fg_UncheckedInteger', an integer that isn't declared to hold one{{.*}}
void fTakes(DMibCastsAwayConst umint _Value);
void f8(CD const *_p) { fTakes(fg_UncheckedInteger(_p)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: '_Value' of 'fTakes' is declared DMibCastsAwayConst, so what is given to it may be changed, but here it is given 'fg_UncheckedInteger', an integer that isn't declared to hold a pointer{{.*}}
CD *f9(CD const *_p) { return (CD *)fNotDeclared((umint)_p); } // W as the integer result of any function that isn't declared
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: a pointer to non-const is made here from 'fNotDeclared', an integer that isn't declared to hold one{{.*}}
// Misuses: only an integer or pointer parameter.
void fBad1(DMibUncheckedAddress umint &_Value); // W
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: '_Value' is declared DMibUncheckedAddress, but it is neither an integer nor a pointer; the annotation is for an integer or pointer parameter of a conversion between integers and addresses (fg_UncheckedAddress, fg_UncheckedInteger), which is a misuse: it credits nothing [malterlib-cast-away-const]
void fBad2(DMibUncheckedAddress CD _Value); // W
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: '_Value' is declared DMibUncheckedAddress, but it is neither an integer nor a pointer{{.*}}
void fBad3(DMibUncheckedAddress bool _bValue); // W
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: '_bValue' is declared DMibUncheckedAddress, but it is neither an integer nor a pointer{{.*}}
DMibUncheckedAddress umint fBad4(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'fBad4' is declared DMibUncheckedAddress, but it isn't a parameter; the annotation is for an integer or pointer parameter{{.*}}
struct CBad { DMibUncheckedAddress umint m_Value; }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'm_Value' is declared DMibUncheckedAddress, but it isn't a parameter{{.*}}
template <typename tf_CType>
void fBad5(DMibUncheckedAddress tf_CType _Value) {} // W in its instantiation with a class
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: '_Value' is declared DMibUncheckedAddress, but it is neither an integer nor a pointer{{.*}}
void f10() { fBad5(CD{}); fBad5(umint(1)); }
CD *f11(umint _i) { return fg_Address<CD *>(_i); }
