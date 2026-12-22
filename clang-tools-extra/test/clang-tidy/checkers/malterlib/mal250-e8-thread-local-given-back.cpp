// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -fblocks -I %S/Inputs

// What a function gives back may be what it is given, by the type of its result, where its declaration doesn't say what it gives:
// a pointer to thread-local data is followed through it to where that is stored. // W wrong, // C correct.
#include "malterlib-concurrency.h"
#include "malterlib-not-given-back.h"
thread_local int t_Value; inline int g_Value;
struct CView { int *m_pValue; }; inline CView g_View; inline int *g_pValue; inline int g_Copy;
namespace NX { template <typename T> T &&fg_Forward(T &_V); template <typename T> T &&fg_Move(T &&_V) { return static_cast<T &&>(_V); } }
int *fg_Id(int *_p); int *fg_IdRef(int *&_rp); CView fg_Hold(int *_p); CView fg_Trim(CView _View); int fg_Read(int *_p); CView &&fg_Same(CView &&_View);
DMibReturnsNew int *fg_New(int *_p); int *fg_Other(DMibNotGivenBack int *_p);
inline void w01() { g_pValue = fg_Id(&t_Value); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: a pointer to thread-local data is stored in the variable 'g_pValue', which can outliv{{.*}}
inline void w02() { int *p = &t_Value; g_pValue = NX::fg_Forward(p); } // W by a reference to the pointer
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: a pointer to thread-local data is stored in the variable 'g_pValue', which can outliv{{.*}}
inline void w03() { int *p = &t_Value; g_pValue = fg_IdRef(p); } // W the pointer it is bound to
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: a pointer to thread-local data is stored in the variable 'g_pValue', which can outliv{{.*}}
inline void w04() { g_View = NX::fg_Move(CView{&t_Value}); } // W an object that holds it, its body seen
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: a pointer to thread-local data is stored in the member 'm_pValue', which can outlive {{.*}}
inline void w05() { g_View = fg_Same(CView{&t_Value}); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: a pointer to thread-local data is stored in the member 'm_pValue', which can outlive {{.*}}
inline void w06() { g_View = fg_Hold(&t_Value); } // W held by what it gives
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: a pointer to thread-local data is given to 'fg_Hold', which stores it where it can ou{{.*}}
inline void w07() { g_View = fg_Trim(CView{&t_Value}); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: a pointer to thread-local data is stored in the member 'm_pValue', which can outlive {{.*}}
inline void c01() { g_Copy = fg_Read(&t_Value); } // C a number
inline void c02() { g_pValue = fg_New(&t_Value); } // C declared to give a new object
inline void c03() { g_pValue = fg_Other(&t_Value); } // C declared not to give it back
inline void c04() { g_pValue = fg_Id(&g_Value); } // C not thread-local
inline void c05() { int *p = fg_Id(&t_Value); (void)*p; } // C stays local
