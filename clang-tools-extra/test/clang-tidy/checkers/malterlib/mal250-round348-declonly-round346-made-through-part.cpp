// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 348: the declaration-only variant of mal250-round346-made-through-part.cpp (every body of a
// function declared DMibReturnsPart removed), pinned: the annotation alone
// supplies the answer there.
// Round 346, thread-local finding 1: an object made in an argument and given
// to a callee that names it as a part (DMibReturnsPart, also the object form)
// goes on to where the call's result goes, the object itself of the place
// class, a copy of it of the value class, as for a recognised move; the
// sites of the table in PROOF-AUDIT ("Call boundaries of the thread-local
// machinery") each pinned here or where it names (lines marked // W must
// warn, // C must stay clean).
#include "malterlib-actor-phase.h"
struct CPlain { int m_Value; };
thread_local CPlain t_Plain;
CPlain *g_pOut;
struct CInner
{
	CInner(CPlain *_p) : m_p(_p) {}
	CPlain *m_p;
	DMibReturnsPart() CInner const &f_Self() const;
};
CInner fg_CopyD(DMibReturnsPart() CInner _Inner);
CInner &&fg_PassD(DMibReturnsPart() CInner &&_Inner);
CPlain *fg_PtrD(DMibReturnsPart() CPlain *_p);
CInner g_Inner(nullptr);
CInner g_Array[2] = {CInner(nullptr), CInner(nullptr)};
struct CHolder { CInner m_Inner; };
CHolder g_Holder{CInner(nullptr)};
// A global, as the direct form and a recognised move.
void fg_Direct() { g_Inner = CInner(&t_Plain); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: a pointer to thread-local data is stored in the 'CInner' made of it, which can outlive the{{.*}}
void fg_Moved() { g_Inner = fg_Move(CInner(&t_Plain)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: a pointer to thread-local data is stored in the 'CInner' made of it, which can outlive the{{.*}}
void fg_Copied() { g_Inner = fg_CopyD(CInner(&t_Plain)); } // W (not reported by e2f688c08a3c)
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: a pointer to thread-local data is stored in the 'CInner' made of it, which can outlive the{{.*}}
void fg_Passed() { g_Inner = fg_PassD(CInner(&t_Plain)); } // W (not reported by e2f688c08a3c)
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: a pointer to thread-local data is stored in the 'CInner' made of it, which can outlive the{{.*}}
void fg_Object() { g_Inner = CInner(&t_Plain).f_Self(); } // W (not reported by e2f688c08a3c): the object form
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: a pointer to thread-local data is stored in the 'CInner' made of it, which can outlive the{{.*}}
// Other destinations.
CInner *fg_Heap() { return new CInner(fg_CopyD(CInner(&t_Plain))); } // W (not reported by e2f688c08a3c)
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: a pointer to thread-local data is stored in the 'CInner' made of it, which can outlive the{{.*}}
CInner *fg_HeapDirect() { return new CInner(CInner(&t_Plain)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: a pointer to thread-local data is stored in the 'CInner' made of it, which can outlive the{{.*}}
CInner fg_Return() { return fg_CopyD(CInner(&t_Plain)); } // W (not reported by e2f688c08a3c)
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: a pointer to thread-local data is stored in the 'CInner' made of it, which can outlive the{{.*}}
CInner fg_ReturnDirect() { return CInner(&t_Plain); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: a pointer to thread-local data is stored in the 'CInner' made of it, which can outlive the{{.*}}
void fg_Element() { g_Array[0] = fg_CopyD(CInner(&t_Plain)); } // W (not reported by e2f688c08a3c)
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: a pointer to thread-local data is stored in the 'CInner' made of it, which can outlive the{{.*}}
void fg_ElementDirect() { g_Array[0] = CInner(&t_Plain); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: a pointer to thread-local data is stored in the 'CInner' made of it, which can outlive the{{.*}}
void fg_Out(CInner &o_Inner) { o_Inner = fg_CopyD(CInner(&t_Plain)); } // W (not reported by e2f688c08a3c)
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: a pointer to thread-local data is stored in the 'CInner' made of it, which can outlive the{{.*}}
void fg_OutDirect(CInner &o_Inner) { o_Inner = CInner(&t_Plain); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: a pointer to thread-local data is stored in the 'CInner' made of it, which can outlive the{{.*}}
void fg_OutPointer(CInner *o_pInner) { *o_pInner = fg_CopyD(CInner(&t_Plain)); } // W (not reported by e2f688c08a3c)
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: a pointer to thread-local data is stored in the 'CInner' made of it, which can outlive the{{.*}}
void fg_Aggregate() { g_Holder = CHolder{fg_CopyD(CInner(&t_Plain))}; } // W (not reported by e2f688c08a3c)
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: a pointer to thread-local data is stored in the 'CInner' made of it, which can outlive the{{.*}}
void fg_AggregateDirect() { g_Holder = CHolder{CInner(&t_Plain)}; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: a pointer to thread-local data is stored in the 'CInner' made of it, which can outlive the{{.*}}
// A coroutine's frame.
TCFuture<int> fg_ReadLater(CInner _Inner) { co_await fg_ReadLater(_Inner); co_return 1; }
TCFuture<int> fg_Frame() { co_return co_await fg_ReadLater(fg_CopyD(CInner(&t_Plain))); } // W (not reported by e2f688c08a3c)
// CHECK-MESSAGES: :[[@LINE-1]]:76: warning: a pointer to thread-local data is stored in the 'CInner' made of it, which can outlive the{{.*}}
TCFuture<int> fg_FrameDirect() { co_return co_await fg_ReadLater(CInner(&t_Plain)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: a pointer to thread-local data is stored in the 'CInner' made of it, which can outlive the{{.*}}
// A closure that leaves, made with such an init capture.
struct CFn { template <typename F> CFn(F _f) : m_pFunction(new F(_f)) {} void *m_pFunction; };
CFn *g_pFn;
void fg_Closure() { g_pFn = new CFn([D = fg_CopyD(CInner(&t_Plain))] { (void)D; }); } // W (not reported by e2f688c08a3c)
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: a pointer to thread-local data is stored in the 'CInner' made of it, which can outlive the{{.*}}
void fg_ClosureDirect() { g_pFn = new CFn([D = CInner(&t_Plain)] { (void)D; }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: a pointer to thread-local data is stored in the 'CInner' made of it, which can outlive the{{.*}}
// A function template given a lambda can't be defined elsewhere: its body stays.
template <class F> F fg_SameFunction(DMibReturnsPart() F _f) { return _f; }
void fg_ClosureThrough() { g_pFn = new CFn(fg_SameFunction([p = &t_Plain] { (void)p; })); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: a pointer to thread-local data is stored in the capture of 'p', which can outlive the expr{{.*}}
// A pointer given to a part parameter inside a callee that stores the result (storesParameter).
void fg_KeepThrough(CPlain *_p) { g_pOut = fg_PtrD(_p); }
void fg_KeepDirect(CPlain *_p) { g_pOut = _p; }
void fg_Through() { fg_KeepThrough(&t_Plain); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: a pointer to thread-local data is given to 'fg_KeepThrough', which stores it where it can {{.*}}
void fg_ThroughDirect() { fg_KeepDirect(&t_Plain); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: a pointer to thread-local data is given to 'fg_KeepDirect', which stores it where it can o{{.*}}
void fg_Pointer() { g_pOut = fg_PtrD(&t_Plain); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: a pointer to thread-local data is stored in the variable 'g_pOut', which can outlive the e{{.*}}
