// RUN: %check_clang_tidy -check-suffix=STORAGE -std=c++23-or-later %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.ThreadLocalTypes: 'CData', malterlib-thread-local-storage.ThreadLocalFunctions: 'fg_Listed;fg_ListedForThread'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=COROUTINE -std=c++23-or-later %s malterlib-coroutine-thread-local-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-coroutine-thread-local-reference.ThreadLocalTypes: 'CData', malterlib-coroutine-thread-local-reference.ThreadLocalFunctions: 'fg_Listed;fg_ListedForThread'}}" -- -I %S/Inputs

// MAL-250 piece 5: a function declared to return thread-local data of the
// thread that calls it (DMibReturnsThreadLocal), or of the thread its
// arguments name (DMibReturnsGivenThreadLocal), is credited at its calls by
// both thread-local checks from its declaration, whatever it is given, and
// verified at each return (RULES section 0). Lines marked // W must warn in
// one of the two checks, // C must stay clean in both.
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
struct CData { int m_Value; };
struct CPlain { int m_Value; CPlain *m_pNext; };
CPlain g_Shared;
CPlain &fg_Listed();
CData &fg_ListedForThread(int _ThreadID);
// The user's case: an accessor of a thread_local variable that isn't of a thread-local type.
DMibReturnsThreadLocal inline CPlain &fg_Counter() { static thread_local CPlain s_Plain; return s_Plain; } // C
inline CPlain &fg_CounterUnannotated() { static thread_local CPlain s_Plain; return s_Plain; } // W (returned as)
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:85: warning: a reference to thread-local data is returned as a type that {{.*}}
DMibReturnsThreadLocal CPlain &fg_Hidden();
DMibReturnsThreadLocal CPlain *fg_HiddenPointer(int _iSlot);
DMibReturnsGivenThreadLocal CData &fg_ForThread(int _ThreadID);
// Verification at each return.
DMibReturnsThreadLocal inline CPlain &fg_Wrap() { return fg_Hidden(); } // C
DMibReturnsThreadLocal inline CPlain *fg_WrapPointer() { return &fg_Listed(); } // C
DMibReturnsThreadLocal inline CPlain *fg_Null() { return nullptr; } // C
DMibReturnsThreadLocal inline int *fg_Part() { return &fg_Counter().m_Value; } // C
DMibReturnsThreadLocal inline CPlain &fg_Shared() { return g_Shared; } // W
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:60: warning: 'fg_Shared' is declared to return thread-local data of the t{{.*}}
DMibReturnsThreadLocal inline CPlain *fg_Through() { return fg_Counter().m_pNext; } // W (what it points to isn't the thread's)
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:61: warning: 'fg_Through' is declared to return thread-local data of the {{.*}}
DMibReturnsThreadLocal inline CPlain &fg_Alias(bool _b) { CPlain &Plain = _b ? fg_Counter() : fg_Hidden(); return Plain; } // C
DMibReturnsThreadLocal inline CPlain &fg_AliasMixed(bool _b) { CPlain &Plain = _b ? fg_Counter() : g_Shared; return Plain; } // W
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:117: warning: 'fg_AliasMixed' is declared to return thread-local data of t{{.*}}
DMibReturnsThreadLocal inline CData &fg_WrongThread(int _ThreadID) { return fg_ForThread(_ThreadID); } // W
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:77: warning: 'fg_WrongThread' is declared to return thread-local data of {{.*}}
DMibReturnsGivenThreadLocal inline CData &fg_GivenWrap(int _ThreadID) { return fg_ForThread(_ThreadID); } // C
DMibReturnsGivenThreadLocal inline CData &fg_GivenListed(int _ThreadID) { return fg_ListedForThread(_ThreadID); } // C
DMibReturnsGivenThreadLocal inline CPlain &fg_GivenCaller(int _ThreadID) { return fg_Counter(); } // W
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:83: warning: 'fg_GivenCaller' is declared to return thread-local data of {{.*}}
// Credited at calls, whatever the arguments.
struct CHolder { CPlain *m_pPlain = nullptr; CData *m_pData = nullptr; };
void fg_StoreHidden(CHolder &_Holder) { _Holder.m_pPlain = &fg_Hidden(); } // W
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:60: warning: a pointer to thread-local data is stored in the member 'm_pP{{.*}}
void fg_StoreHiddenPointer(CHolder &_Holder) { _Holder.m_pPlain = fg_HiddenPointer(3); } // W
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:67: warning: a pointer to thread-local data is stored in the member 'm_pP{{.*}}
void fg_StoreGiven(CHolder &_Holder) { _Holder.m_pData = &fg_ForThread(1); } // C
TCFuture<int> fg_CoHidden() { CPlain &Plain = fg_Hidden(); co_await fg_Suspend(); co_return Plain.m_Value; } // W
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:93: warning: 'Plain' refers to thread-local data of the thread that ran b{{.*}}
TCFuture<int> fg_CoHiddenPointer() { CPlain *pPlain = fg_HiddenPointer(1); co_await fg_Suspend(); co_return pPlain->m_Value; } // W
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:109: warning: 'pPlain' refers to thread-local data of the thread that ran {{.*}}
TCFuture<int> fg_CoGiven() { CData &Data = fg_ForThread(1); co_await fg_Suspend(); co_return Data.m_Value; } // C
TCFuture<int> fg_CoAgain() { co_await fg_Suspend(); co_return fg_Hidden().m_Value; } // C
// Declarations.
struct CBase { DMibReturnsThreadLocal virtual CPlain &f_Get(); };
struct CDerived : CBase { CPlain &f_Get() override; }; // W
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:35: warning: 'f_Get' isn't declared to return thread-local data (DMibRetu{{.*}}
struct CDerivedAlike : CBase { DMibReturnsThreadLocal CPlain &f_Get() override; }; // C
CPlain &fg_Later();
DMibReturnsThreadLocal CPlain &fg_Later(); // W
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:32: warning: 'fg_Later' is declared DMibReturnsThreadLocal here, but not {{.*}}
// Members of a class template, operators and a conversion, credited through the template.
template <typename t_CValue>
struct TCPerThread
{
	DMibReturnsThreadLocal t_CValue *f_Get();
	DMibReturnsGivenThreadLocal t_CValue *f_GetForThread(int _ThreadID);
	DMibReturnsThreadLocal t_CValue *operator -> ();
	DMibReturnsThreadLocal t_CValue &operator & ();
	DMibReturnsThreadLocal operator t_CValue * ();
};
TCPerThread<CPlain> g_PerThread;
void fg_StoreGet(CHolder &_Holder) { _Holder.m_pPlain = g_PerThread.f_Get(); } // W
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:57: warning: a pointer to thread-local data is stored in the member 'm_pP{{.*}}
void fg_StoreForThread(CHolder &_Holder) { _Holder.m_pPlain = g_PerThread.f_GetForThread(2); } // C
void fg_StoreArrow(CHolder &_Holder) { _Holder.m_pPlain = g_PerThread->m_pNext; } // C (what it points to)
void fg_StoreAddress(CHolder &_Holder) { _Holder.m_pPlain = &(&g_PerThread); } // W
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:61: warning: a pointer to thread-local data is stored in the member 'm_pP{{.*}}
void fg_StoreConversion(CHolder &_Holder) { _Holder.m_pPlain = g_PerThread; } // W
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:64: warning: a pointer to thread-local data is stored in the member 'm_pP{{.*}}
TCFuture<int> fg_CoArrow() { CPlain *pPlain = g_PerThread.operator->(); co_await fg_Suspend(); co_return pPlain->m_Value; } // W
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:106: warning: 'pPlain' refers to thread-local data of the thread that ran {{.*}}
// A function template, by its instantiations.
template <typename t_CValue>
DMibReturnsThreadLocal t_CValue &fg_Slot();
void fg_StoreSlot(CHolder &_Holder) { _Holder.m_pPlain = &fg_Slot<CPlain>(); } // W
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:58: warning: a pointer to thread-local data is stored in the member 'm_pP{{.*}}

// VERIFY-GRAMMAR.md section D, each line: proven is only what is listed there.
CData &fg_Typed();
inline CPlain &fg_VisibleGetter() { static thread_local CPlain s_Plain; return s_Plain; } // W (returned as)
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:80: warning: a reference to thread-local data is returned as a type that {{.*}}
DMibReturnsThreadLocal inline CData &fg_FromTyped() { return fg_Typed(); } // W (a thread-local type alone proves nothing)
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:62: warning: 'fg_FromTyped' is declared to return thread-local data of th{{.*}}
DMibReturnsThreadLocal inline CPlain &fg_FromVisible() { return fg_VisibleGetter(); } // W (a body isn't consulted)
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:65: warning: 'fg_FromVisible' is declared to return thread-local data of {{.*}}
DMibReturnsThreadLocal inline CData &fg_FromParameter(CData &_Data) { return _Data; } // W
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:78: warning: 'fg_FromParameter' is declared to return thread-local data o{{.*}}
DMibReturnsThreadLocal inline CPlain *fg_TrackedLocal(bool _b)
{
	CPlain *pPlain = &fg_Counter();
	if (_b)
		pPlain = fg_HiddenPointer(1);
	return pPlain; // C
}
DMibReturnsThreadLocal inline CPlain *fg_TrackedLocalMixed(bool _b)
{
	CPlain *pPlain = &fg_Counter();
	if (_b)
		pPlain = &g_Shared;
	return pPlain; // W
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:9: warning: 'fg_TrackedLocalMixed' is declared to return thread-local da{{.*}}
}
DMibReturnsThreadLocal inline int &fg_Element() { static thread_local int s_Values[4]; return s_Values[1]; } // C
DMibReturnsThreadLocal inline CPlain &fg_Comma() { return (void(), fg_Counter()); } // C
DMibReturnsGivenThreadLocal inline CPlain &fg_GivenThreadLocalVariable(int _ThreadID) { static thread_local CPlain s_Plain; return s_Plain; } // W
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:132: warning: 'fg_GivenThreadLocalVariable' is declared to return thread-l{{.*}}
