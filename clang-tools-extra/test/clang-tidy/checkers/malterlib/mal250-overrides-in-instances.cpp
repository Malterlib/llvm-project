// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// An override that only an instantiation has, as its base depends on a parameter, is judged wherever the instantiation has it: also in the declaration of an instance of a generic closure, and in one that another file makes. (W: reported. C: not.)
#include "malterlib-concurrency.h"
template <typename T> struct TCB { DMibReturnsThreadLocal virtual int &f_G(); virtual ~TCB(); };

// The declaration of an instance of a generic closure.
auto g_f1 = []<typename T>(T, int = [] { struct CD : TCB<T> { int &f_G() override; }; return 1; }()) { return 1; }; int g_n1 = g_f1(char()); // W a default argument
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: 'f_G' isn't declared to return thread-local data (DMibReturnsThreadLocal, DMibReturnsGivenThreadLocal) as 'f_G', which it overrides, is; declare them the same [malterlib-thread-local-storage]
auto g_f2 = []<typename T>(T) -> decltype([] { struct CD : TCB<T> { int &f_G() override; }; return 1; }()) { return 1; }; int g_n2 = g_f2(char()); // W the type of the result
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: 'f_G' isn't declared to return thread-local data (DMibReturnsThreadLocal, DMibReturnsGivenThreadLocal) as 'f_G', which it overrides, is; declare them the same [malterlib-thread-local-storage]
auto g_f3 = []<typename T>(T, decltype([] { struct CD : TCB<T> { int &f_G() override; }; return 1; }()) = 1) { return 1; }; int g_n3 = g_f3(char()); // W the type of a parameter
// CHECK-MESSAGES: :[[@LINE-1]]:71: warning: 'f_G' isn't declared to return thread-local data (DMibReturnsThreadLocal, DMibReturnsGivenThreadLocal) as 'f_G', which it overrides, is; declare them the same [malterlib-thread-local-storage]
int fg_4() { return sizeof([]<typename T>(T) -> decltype([] { struct CD : TCB<T> { int &f_G() override; }; return 1; }()) { return 1; }(char())); } // W of one that is only declared
// CHECK-MESSAGES: :[[@LINE-1]]:89: warning: 'f_G' isn't declared to return thread-local data (DMibReturnsThreadLocal, DMibReturnsGivenThreadLocal) as 'f_G', which it overrides, is; declare them the same [malterlib-thread-local-storage]
int fg_5() { return [](auto) { return []<typename T>(T, int = [] { struct CD : TCB<T> { int &f_G() override; }; return 1; }()) { return 1; }(char()); }(1); } // W of a closure in one
// CHECK-MESSAGES: :[[@LINE-1]]:94: warning: 'f_G' isn't declared to return thread-local data (DMibReturnsThreadLocal, DMibReturnsGivenThreadLocal) as 'f_G', which it overrides, is; declare them the same [malterlib-thread-local-storage]
template <typename U> int fg_6() { return []<typename T>(T, int = [] { struct CD : TCB<T> { int &f_G() override; }; return 1; }()) { return 1; }(U()); } int g_n6 = fg_6<char>(); // W in a function template
// CHECK-MESSAGES: :[[@LINE-1]]:98: warning: 'f_G' isn't declared to return thread-local data (DMibReturnsThreadLocal, DMibReturnsGivenThreadLocal) as 'f_G', which it overrides, is; declare them the same [malterlib-thread-local-storage]
auto g_f7 = []<typename T>(T, int = [] { struct CD : TCB<T> { DMibReturnsThreadLocal int &f_G() override; }; return 1; }()) { return 1; }; int g_n7 = g_f7(char()); // C declared the same

// The body of a generic closure in what another file makes.
template <typename U> struct TC8 { inline int f() { return []<typename T>(T) { struct CD : TCB<T> { int &f_G() override; }; return 1; }(U()); } }; extern template struct TC8<char>; int g_n8 = TC8<char>().f(); // W a member function of a class
// CHECK-MESSAGES: :[[@LINE-1]]:106: warning: 'f_G' isn't declared to return thread-local data (DMibReturnsThreadLocal, DMibReturnsGivenThreadLocal) as 'f_G', which it overrides, is; declare them the same [malterlib-thread-local-storage]
template <typename U> constexpr int fg_9() { return []<typename T>(T) { struct CD : TCB<T> { int &f_G() override; }; return 1; }(U()); } extern template int fg_9<char>(); int g_n9 = fg_9<char>(); // W a function
// CHECK-MESSAGES: :[[@LINE-1]]:99: warning: 'f_G' isn't declared to return thread-local data (DMibReturnsThreadLocal, DMibReturnsGivenThreadLocal) as 'f_G', which it overrides, is; declare them the same [malterlib-thread-local-storage]
template <typename U> struct TC10 { inline int f() { return []<typename T>(T) { return [](auto _x) { struct CD : TCB<decltype(_x)> { int &f_G() override; }; return 1; }(T()); }(U()); } }; extern template struct TC10<char>; int g_n10 = TC10<char>().f(); // W a closure in one
// CHECK-MESSAGES: :[[@LINE-1]]:139: warning: 'f_G' isn't declared to return thread-local data (DMibReturnsThreadLocal, DMibReturnsGivenThreadLocal) as 'f_G', which it overrides, is; declare them the same [malterlib-thread-local-storage]
template <typename U> struct TC11 { inline int f() { struct CD : TCB<U> { int &f_G() override; }; return 1; } }; extern template struct TC11<char>; int g_n11 = TC11<char>().f(); // W not in a closure
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: 'f_G' isn't declared to return thread-local data (DMibReturnsThreadLocal, DMibReturnsGivenThreadLocal) as 'f_G', which it overrides, is; declare them the same [malterlib-thread-local-storage]
template <typename U> struct TC12 { inline int f() { return []<typename T>(T) { struct CD : TCB<T> { DMibReturnsThreadLocal int &f_G() override; }; return 1; }(U()); } }; extern template struct TC12<char>; int g_n12 = TC12<char>().f(); // C declared the same

// The body and the declaration of one instance.
auto g_f13 = []<typename T>(T, int = [] { struct CD : TCB<T> { int &f_G() override; }; return 1; }()) { struct CE : TCB<T *> { int &f_G() override; }; return 1; }; int g_n13 = g_f13(char()); // W twice
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'f_G' isn't declared to return thread-local data (DMibReturnsThreadLocal, DMibReturnsGivenThreadLocal) as 'f_G', which it overrides, is; declare them the same [malterlib-thread-local-storage]
// CHECK-MESSAGES: :[[@LINE-2]]:133: warning: 'f_G' isn't declared to return thread-local data (DMibReturnsThreadLocal, DMibReturnsGivenThreadLocal) as 'f_G', which it overrides, is; declare them the same [malterlib-thread-local-storage]
