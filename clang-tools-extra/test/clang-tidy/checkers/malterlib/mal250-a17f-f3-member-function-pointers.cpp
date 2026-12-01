// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Assignment 17f, item 3 (F3, the fourth engine audit's var/a3m.cpp): a constant becomes a value in ONE function,
// one case per kind of constant; a constant pointer to a member function is a formation, reported where the constant
// is initialized (a constant variable read without an odr-use forms nothing again).
#include "malterlib-actor-phase.h"
// Attack 3: member function pointers in constant initializations.
struct CM { void f_Need(DMibStaticStorage int const *_p); static void fs_Need(DMibStaticStorage int const *_p); };
using PM = void (CM::*)(int const *);
struct CEntry { PM m_pf; };
constexpr CEntry gc_Table[] = {{&CM::f_Need}}; // B
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: a pointer to 'f_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStora{{.*}}
constexpr PM gc_pf = &CM::f_Need; // B
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: a pointer to 'f_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStora{{.*}}
PM g_pf = &CM::f_Need; // B dynamic? (constant initialized)
// CHECK-MESSAGES: :[[@LINE-1]]:11: warning: a pointer to 'f_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStora{{.*}}
inline constexpr PM gc_pfI = &CM::f_Need; // B
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: a pointer to 'f_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStora{{.*}}
struct CS { static constexpr PM mc_pf = &CM::f_Need; }; // B
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: a pointer to 'f_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStora{{.*}}
void m1(CM &_M) { int Local = 0; (_M.*gc_Table[0].m_pf)(&Local); }
void m2(CM &_M) { int Local = 0; (_M.*gc_pf)(&Local); }
void m3(CM &_M) { int Local = 0; static constexpr PM s_pf = &CM::f_Need; (_M.*s_pf)(&Local); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: a pointer to 'f_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStora{{.*}}
void m4(CM &_M) { int Local = 0; static PM s_pf = &CM::f_Need; (_M.*s_pf)(&Local); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: a pointer to 'f_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStora{{.*}}
void m5(CM &_M) { int Local = 0; constexpr PM c_pf = &CM::f_Need; (_M.*c_pf)(&Local); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: a pointer to 'f_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStora{{.*}}
void m6(CM &_M) { int Local = 0; PM pf = &CM::f_Need; (_M.*pf)(&Local); } // B automatic
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: a pointer to 'f_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStora{{.*}}
void m7(CM &_M) { int Local = 0; static constexpr CEntry s_T[] = {{&CM::f_Need}}; (_M.*s_T[0].m_pf)(&Local); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: a pointer to 'f_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStora{{.*}}
void m8(CM &_M) { int Local = 0; thread_local PM t_pf = &CM::f_Need; (_M.*t_pf)(&Local); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: a pointer to 'f_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStora{{.*}}
constinit PM g_pfCI = &CM::f_Need; // B
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: a pointer to 'f_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStora{{.*}}
void m9() { int Local = 0; static constexpr void (*s_f)(int const *) = &CM::fs_Need; s_f(&Local); } // B static member function, control
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: a pointer to 'fs_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
