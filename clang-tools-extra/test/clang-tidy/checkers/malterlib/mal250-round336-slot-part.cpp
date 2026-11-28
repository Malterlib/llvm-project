// RUN: %check_clang_tidy -check-suffix=PHASE -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=STORAGE -std=c++23-or-later %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 336, thread-local finding 1: DMibReturnsPart naming a slot (a
// pointer, iterator or handle, in the parameter, object and member forms)
// while the result can only be what is loaded from it is a misuse at the
// declaration, credited nowhere (no // W or // C marks: the pins are the
// result; each declaration is reported, and each call is judged as one of
// a function not declared so).
#include "malterlib-actor-phase.h"
struct CPlain { int m_Value; CPlain *m_pNext; };
struct CIter { CPlain *m_p; CPlain &operator*() const; CPlain *operator->() const; CIter &operator++(); bool operator==(CIter const &) const; };
struct CHolder { CPlain *m_pData; DMibReturnsPart(m_pData) CPlain *f_Get(); };
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:68: warning: 'f_Get' is declared to return a part of its member 'm_pData' (DMibReturnsPart), which is a{{.*}}
CPlain *fg_Load(DMibReturnsPart() CPlain **_pp);              // (a) pointer to a slot
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:44: warning: '_pp' is declared to be what 'fg_Load' returns a part of (DMibReturnsPart), but it refers {{.*}}
CPlain &fg_Elem(DMibReturnsPart() CIter const &_It);          // (b) reference to an iterator slot
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:48: warning: '_It' is declared to be what 'fg_Elem' returns a part of (DMibReturnsPart), but it refers {{.*}}
CPlain *fg_LoadRef(DMibReturnsPart() CPlain *&_rp);           // control: the round 329 misuse
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:47: warning: '_rp' is declared to be what 'fg_LoadRef' returns a part of (DMibReturnsPart), but it refe{{.*}}
thread_local CPlain *t_pData;
thread_local CIter t_It;
thread_local CHolder t_Holder;
thread_local CPlain t_Data;
DMibReturnsThreadLocal CPlain *fg_A() { return fg_Load(&t_pData); }
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:48: warning: 'fg_A' is declared to return thread-local data of the thread that calls it (DMibReturnsThr{{.*}}
DMibReturnsThreadLocal CPlain *fg_B() { return &fg_Elem(t_It); }
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:48: warning: 'fg_B' is declared to return thread-local data of the thread that calls it (DMibReturnsThr{{.*}}
DMibReturnsThreadLocal CPlain *fg_C() { return t_Holder.f_Get(); }
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:48: warning: 'fg_C' is declared to return thread-local data of the thread that calls it (DMibReturnsThr{{.*}}
DMibReturnsThreadLocal CPlain *fg_Ctl1() { return fg_LoadRef(t_pData); }
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:51: warning: 'fg_Ctl1' is declared to return thread-local data of the thread that calls it (DMibReturns{{.*}}
DMibReturnsThreadLocal CPlain *fg_Ctl2() { return t_pData; }
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:51: warning: 'fg_Ctl2' is declared to return thread-local data of the thread that calls it (DMibReturns{{.*}}
DMibReturnsThreadLocal CPlain *fg_Ctl3() { return &*t_It; }
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:51: warning: 'fg_Ctl3' is declared to return thread-local data of the thread that calls it (DMibReturns{{.*}}
void fg_SA() { fg_Load(&t_pData)->m_pNext = &t_Data; }
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:45: warning: a pointer to thread-local data is stored in the member 'm_pNext', which can outlive the ex{{.*}}
void fg_SB() { fg_Elem(t_It).m_pNext = &t_Data; }
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:40: warning: a pointer to thread-local data is stored in the member 'm_pNext', which can outlive the ex{{.*}}
void fg_SC() { t_Holder.f_Get()->m_pNext = &t_Data; }
void fg_SCtl() { t_pData->m_pNext = &t_Data; }
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:37: warning: a pointer to thread-local data is stored in the member 'm_pNext', which can outlive the ex{{.*}}
