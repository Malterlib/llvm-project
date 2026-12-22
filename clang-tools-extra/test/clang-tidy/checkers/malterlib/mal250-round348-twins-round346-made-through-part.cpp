// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" %s -- -std=c++23 -I %S/Inputs 2>&1 | sed -n -E 's/^.*[.]cpp:([0-9]+:[0-9]+): warning: (.*)$/\1 \2/p' | sort > %t.thread-local-storage.annotated
// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" %s -- -std=c++23 -I %S/Inputs -DMAL_UNANNOTATED 2>&1 | sed -n -E 's/^.*[.]cpp:([0-9]+:[0-9]+): warning: (.*)$/\1 \2/p' | sort > %t.thread-local-storage.plain
// RUN: diff %t.thread-local-storage.annotated %t.thread-local-storage.plain

// Round 348: the twins of mal250-round346-made-through-part.cpp, the property of the either/or
// design: with every function declared DMibReturnsPart that has a body the
// walk follows (the declaration-only and the virtual ones are made
// unannotated in both runs), the annotated and the unannotated run give
// identical reports.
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
	 CInner const &f_Self() const;
};
CInner fg_CopyD( CInner _Inner);
CInner &&fg_PassD( CInner &&_Inner);
CPlain *fg_PtrD( CPlain *_p);
CInner g_Inner(nullptr);
CInner g_Array[2] = {CInner(nullptr), CInner(nullptr)};
struct CHolder { CInner m_Inner; };
CHolder g_Holder{CInner(nullptr)};
// A global, as the direct form and a recognised move.
void fg_Direct() { g_Inner = CInner(&t_Plain); } // W
void fg_Moved() { g_Inner = fg_Move(CInner(&t_Plain)); } // W
void fg_Copied() { g_Inner = fg_CopyD(CInner(&t_Plain)); } // W (not reported by e2f688c08a3c)
void fg_Passed() { g_Inner = fg_PassD(CInner(&t_Plain)); } // W (not reported by e2f688c08a3c); known silent real defect: waits for the shared type function
void fg_Object() { g_Inner = CInner(&t_Plain).f_Self(); } // W (not reported by e2f688c08a3c): the object form
// Other destinations.
CInner *fg_Heap() { return new CInner(fg_CopyD(CInner(&t_Plain))); } // W (not reported by e2f688c08a3c)
CInner *fg_HeapDirect() { return new CInner(CInner(&t_Plain)); } // W
CInner fg_Return() { return fg_CopyD(CInner(&t_Plain)); } // W (not reported by e2f688c08a3c)
CInner fg_ReturnDirect() { return CInner(&t_Plain); } // W
void fg_Element() { g_Array[0] = fg_CopyD(CInner(&t_Plain)); } // W (not reported by e2f688c08a3c)
void fg_ElementDirect() { g_Array[0] = CInner(&t_Plain); } // W
void fg_Out(CInner &o_Inner) { o_Inner = fg_CopyD(CInner(&t_Plain)); } // W (not reported by e2f688c08a3c)
void fg_OutDirect(CInner &o_Inner) { o_Inner = CInner(&t_Plain); } // W
void fg_OutPointer(CInner *o_pInner) { *o_pInner = fg_CopyD(CInner(&t_Plain)); } // W (not reported by e2f688c08a3c)
void fg_Aggregate() { g_Holder = CHolder{fg_CopyD(CInner(&t_Plain))}; } // W (not reported by e2f688c08a3c)
void fg_AggregateDirect() { g_Holder = CHolder{CInner(&t_Plain)}; } // W
// A coroutine's frame.
TCFuture<int> fg_ReadLater(CInner _Inner) { co_await fg_ReadLater(_Inner); co_return 1; }
TCFuture<int> fg_Frame() { co_return co_await fg_ReadLater(fg_CopyD(CInner(&t_Plain))); } // W (not reported by e2f688c08a3c)
TCFuture<int> fg_FrameDirect() { co_return co_await fg_ReadLater(CInner(&t_Plain)); } // W
// A closure that leaves, made with such an init capture.
struct CFn { template <typename F> CFn(F _f) : m_pFunction(new F(_f)) {} void *m_pFunction; };
CFn *g_pFn;
void fg_Closure() { g_pFn = new CFn([D = fg_CopyD(CInner(&t_Plain))] { (void)D; }); } // W (not reported by e2f688c08a3c)
void fg_ClosureDirect() { g_pFn = new CFn([D = CInner(&t_Plain)] { (void)D; }); } // W
template <class F> F fg_SameFunction(DMibReturnsPart() F _f) { return _f; }
void fg_ClosureThrough() { g_pFn = new CFn(fg_SameFunction([p = &t_Plain] { (void)p; })); } // W
// A pointer given to a part parameter inside a callee that stores the result (storesParameter).
void fg_KeepThrough(CPlain *_p) { g_pOut = fg_PtrD(_p); }
void fg_KeepDirect(CPlain *_p) { g_pOut = _p; }
void fg_Through() { fg_KeepThrough(&t_Plain); } // W
void fg_ThroughDirect() { fg_KeepDirect(&t_Plain); } // W
void fg_Pointer() { g_pOut = fg_PtrD(&t_Plain); } // W
