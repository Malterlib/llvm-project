// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 350, static-storage finding 1 (the shared body walk): user-written
// code is visited in its semantic form: of a `co_return` with braces the
// initialization of the returned value in the promise's `return_value` call,
// an aggregate's annotated member or a constructor's annotated parameter,
// for DMibStaticStorage and DMibActorEntriesOf alike, as `return`,
// `co_yield` and the written type already were (lines marked // W must warn,
// // C must stay clean).
#include "malterlib-actor-phase.h"
struct CDescription { int m_Id = 0; };
CDescription const *fg_Plain();
inline constexpr CDescription gc_Description{1};
struct COperation
{
	DMibStaticStorage CDescription const *m_pDescription = nullptr;
	int m_Count = 0;
};
struct CHolder
{
	CHolder(DMibStaticStorage CDescription const *_p) : m_p(_p) {}
	DMibStaticStorage CDescription const *m_p = nullptr;
};
TCFuture<COperation> fg_Field() { co_return {fg_Plain(), 1}; } // W (not reported by bfd9062ece88)
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'm_pDescription' is declared to point to what has static storage duration (DMibStaticStorage), but what is giv{{.*}}
TCFuture<CHolder> fg_Constructor() { co_return {fg_Plain()}; } // W (not reported by bfd9062ece88)
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it her{{.*}}
TCFuture<COperation> fg_Typed() { co_return COperation{fg_Plain(), 1}; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 'm_pDescription' is declared to point to what has static storage duration (DMibStaticStorage), but what is giv{{.*}}
TCFuture<COperation> fg_FieldStatic() { co_return {&gc_Description, 1}; } // C
TCFuture<CHolder> fg_ConstructorStatic() { co_return {&gc_Description}; } // C
COperation fg_Return() { return {fg_Plain(), 1}; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'm_pDescription' is declared to point to what has static storage duration (DMibStaticStorage), but what is giv{{.*}}
struct CEntry { int m_Value = 0; };
inline CEntry g_Foreign;
template <typename T> struct TCPool { T &f_InsertLast(); T *f_GetFirst(); };
struct CCursor // W the class rule of DMibActorEntriesOf
// CHECK-MESSAGES: :[[@LINE-1]]:8: warning: 'CCursor' declares 'm_pCurrent', a member declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but its {{.*}}
{
	DMibActorEntries(Destroy) TCPool<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) CEntry *m_pCurrent = nullptr;
};
struct CMade // W the class rule of DMibActorEntriesOf
// CHECK-MESSAGES: :[[@LINE-1]]:8: warning: 'CMade' declares 'm_pCurrent', a member declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but its co{{.*}}
{
	CMade(DMibActorEntriesOf(mp_Pool) CEntry *_pEntry) : m_pCurrent(_pEntry) {}
	DMibActorEntries(Destroy) TCPool<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) CEntry *m_pCurrent = nullptr;
};
TCFuture<CCursor> fg_EntriesField() { co_return {{}, &g_Foreign}; } // W (not reported by bfd9062ece88): an annotated member
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'm_pCurrent' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here {{.*}}
TCFuture<CMade> fg_EntriesConstructor() { co_return {&g_Foreign}; } // W (not reported by bfd9062ece88): an annotated constructor parameter
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: '_pEntry' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may{{.*}}
TCFuture<CCursor> fg_EntriesNull() { co_return {{}, nullptr}; } // C null
CCursor fg_EntriesReturn() { return {{}, &g_Foreign}; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'm_pCurrent' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here {{.*}}
