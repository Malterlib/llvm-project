// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Assignment 17d, U-B (the third engine audit): a pointer formation is every function value in the IR that isn't
// the callee of a direct call or the binder's target, found by scanning operands (constants included); a lambda's
// conversion to a function pointer gives the function value of its call operator, in a constant initializer too.
#include "malterlib-actor-phase.h"
// Mechanism 4: pointer formation by the value.
inline constexpr int gc_X = 1;
void fg_Need(DMibStaticStorage int const *_p);
using FNeed = void (*)(int const *);
using FNeedRef = void (&)(int const *);
struct CS { void f_Need(DMibStaticStorage int const *_p); static void fs_Need(DMibStaticStorage int const *_p); };
struct CBase { virtual void f_V(DMibStaticStorage int const *_p); };
struct CDerived : CBase { void f_V(DMibStaticStorage int const *_p) override; };
struct CDerivedPlain : CBase { void f_V(int const *_p) override; }; // B? overrider without the annotation (§4.2)
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: '_p' of 'f_V' isn't declared to point to what has static storage duration (DMibStaticStorage) as the same parameter{{.*}}
struct CFunctor { void operator ()(DMibStaticStorage int const *_p) const; };
constexpr FNeed gc_aTable[] = {fg_Need, nullptr}; // B constexpr array at namespace scope
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
struct CTable { FNeed m_f; };
constexpr CTable gc_Table{fg_Need}; // B constexpr struct at namespace scope
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
void i1(int _i) { int Local = 0; gc_aTable[_i](&Local); }
void i2() { int Local = 0; gc_Table.m_f(&Local); }
void i3(CS &_s) { int Local = 0; void (CS::*pm)(int const *) = &CS::f_Need; (_s.*pm)(&Local); } // B pointer to member in a variable
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: a pointer to 'f_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStora{{.*}}
FNeedRef fg_GetRef() { return fg_Need; } // B function reference returned
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
void i4() { int Local = 0; fg_GetRef()(&Local); }
template <typename T> void fg_CallStatic(int const *_p) { T::fs_Need(_p); } // B in instantiation (direct call, argument unproven)
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void i5() { int Local = 0; fg_CallStatic<CS>(&Local); }
void i6(CFunctor const &_f) { int Local = 0; auto pm = &CFunctor::operator(); (_f.*pm)(&Local); } // B &operator()
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: a pointer to 'operator()', which has a parameter declared to point to what has static storage duration (DMibStaticS{{.*}}
void i7(CBase &_b) { int Local = 0; _b.f_V(&Local); } // B direct virtual call: argument verified
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void i8(CBase &_b) { int Local = 0; auto pm = &CBase::f_V; (_b.*pm)(&Local); } // B address of the virtual
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: a pointer to 'f_V', which has a parameter declared to point to what has static storage duration (DMibStaticStorage){{.*}}
void i9() { int Local = 0; NMib::NFunction::TCFunction<void (int const *)> f = fg_Need; f(&Local); } // B TCFunction from the function
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
void i10() { int Local = 0; NMib::NFunction::TCFunction<void (int const *)> f = CFunctor{}; f(&Local); } // B TCFunction from a functor
struct CDmi { FNeed m_f = fg_Need; }; // B DMI
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
void i11() { int Local = 0; CDmi d; d.m_f(&Local); }
void i12() { int Local = 0; static FNeed s_f = [](DMibStaticStorage int const *_p) { (void)_p; }; s_f(&Local); } // B lambda's static invoker in a static local
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: a pointer to the lambda's call operator, which has a parameter declared DMibStaticStorage, can call it with what is{{.*}}
void i13() { int Local = 0; static FNeed s_f = +[](DMibStaticStorage int const *_p) { (void)_p; }; s_f(&Local); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: a pointer to the lambda's call operator, which has a parameter declared DMibStaticStorage, can call it with what is{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:49: warning: a pointer to the lambda's call operator, which has a parameter declared DMibStaticStorage, can call it with what is{{.*}}
template <FNeed tf_f> struct TCHolder { static constexpr FNeed mc_f = tf_f; };
// CHECK-MESSAGES: :[[@LINE-1]]:71: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
void i14() { int Local = 0; TCHolder<fg_Need>::mc_f(&Local); } // B NTTP stored in a static member
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
void i15() { int Local = 0; auto &&f = fg_Need; f(&Local); } // B? reference to a function: direct? (audit 2 held)
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
void i16() { int Local = 0; FNeed f = &CS::fs_Need; f(&Local); } // B static member function
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: a pointer to 'fs_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
void i17() { int Local = 0; void (*f)(int const *) = nullptr; if (!f) f = fg_Need; f(&Local); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:75: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
void i18() { int Local = 0; auto l = [](DMibStaticStorage int const *_p) { (void)_p; }; void (*f)(int const *) = l; f(&Local); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: a pointer to the lambda's call operator, which has a parameter declared DMibStaticStorage, can call it with what is{{.*}}
void i19() { int Local = 0; NMib::NFunction::TCFunction<void (int const *)> f = [](DMibStaticStorage int const *_p) { (void)_p; }; f(&Local); } // B closure object into TCFunction
CDerivedPlain g_Plain;
