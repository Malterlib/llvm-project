// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// DMibFreshStorage on a function: its result is newly obtained storage that designates nothing of any argument or of the
// object it is called on (the allocators take a size in and out by reference and return a pointer). At the caller
// (KeptConstParameters) a call of it gives back nothing of what it is given: a local given by reference or by address,
// as the size, isn't a view the result keeps. In its body each return that provably is a part of a parameter or of the
// object is reported; what can't be told is trusted. W: reported in both runs unless marked KEPT; C: clean.
#include "malterlib-actor-phase.h"
typedef unsigned long umint;
void *fg_AllocPlain(umint &_Size);
DMibFreshStorage void *fg_Alloc(umint &_Size);
DMibFreshStorage char *fg_AllocP(umint *_pSize);
struct CHolder { char *m_pData = nullptr; };
char *g_pData = nullptr;
// The caller.
void c1(CHolder &o_Holder, umint _n) { umint Size = _n; o_Holder.m_pData = (char *)fg_Alloc(Size); } // C
void c2(CHolder &o_Holder, umint _n) { umint Size = _n; o_Holder.m_pData = (char *)fg_AllocPlain(Size); } // W undeclared: a `void *` result may be the address of the size given by reference (R67)
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:76: warning: 'Size' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here{{.*}}
void c3(umint _n) { umint Size = _n; g_pData = fg_AllocP(&Size); } // C
// The function.
static char s_Buffer[16];
DMibFreshStorage char *fg_B1(umint &_Size) { return s_Buffer; } // C static storage
DMibFreshStorage char *fg_B2(char *_pData) { return _pData; } // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:53: warning: 'fg_B2' is declared to give new storage (DMibFreshStorage){{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:53: warning: 'fg_B2' is declared to give new storage (DMibFreshStorage){{.*}}
DMibFreshStorage char *fg_B3(char *_pData) { return _pData + 1; } // W a step of it
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:53: warning: 'fg_B3' is declared to give new storage (DMibFreshStorage){{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:53: warning: 'fg_B3' is declared to give new storage (DMibFreshStorage){{.*}}
DMibFreshStorage char *fg_B4(char **_ppData) { return *_ppData; } // C what it points to isn't told
DMibFreshStorage char *fg_B5(umint &_Size) { return nullptr; } // C
DMibFreshStorage char *fg_B6(char (&_Buffer)[4]) { return &_Buffer[1]; } // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:59: warning: 'fg_B6' is declared to give new storage (DMibFreshStorage){{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:59: warning: 'fg_B6' is declared to give new storage (DMibFreshStorage){{.*}}
struct CAlloc
{
	char m_Data[8];
	char *m_pOther = nullptr;
	DMibFreshStorage char *f_A() { return m_Data; } // W a part of the object
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:40: warning: 'f_A' is declared to give new storage (DMibFreshStorage){{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:40: warning: 'f_A' is declared to give new storage (DMibFreshStorage){{.*}}
	DMibFreshStorage char *f_B() { return m_pOther; } // C what it points to isn't told
	DMibFreshStorage char *f_C(umint &_Size) { return s_Buffer; } // C
};
// Misuses: it is for a function.
DMibFreshStorage int g_Misplaced; // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:22: warning: 'g_Misplaced' is declared with an annotation ('malterlib-fresh-storage') on a declaration kind it isn't for{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:22: warning: 'g_Misplaced' is declared with an annotation ('malterlib-fresh-storage') on a declaration kind it isn't for{{.*}}
void fg_Param(DMibFreshStorage int _i); // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:36: warning: '_i' is declared with an annotation ('malterlib-fresh-storage') on a declaration kind it isn't for{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:36: warning: '_i' is declared with an annotation ('malterlib-fresh-storage') on a declaration kind it isn't for{{.*}}
