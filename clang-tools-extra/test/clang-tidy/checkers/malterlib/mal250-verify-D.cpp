// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.ThreadLocalTypes: 'CData'}}" -- -I %S/Inputs

// VERIFY-GRAMMAR D, a return of a function declared DMibReturnsThreadLocal:
// the lines the rewrite of A-C settled for D as well (accepted, marked C;
// reported, marked W): a tracked local, a recognised move, the conversions
// of B.
#include "malterlib-actor-phase.h"
struct CPlain { int m_Value; operator CPlain *(); };
struct CDerived : CPlain {};
CPlain g_Shared;
DMibReturnsThreadLocal CPlain &fg_Hidden();
DMibReturnsThreadLocal CDerived &fg_HiddenDerived();
void fg_Untrack(CPlain *&_rp);
DMibReturnsThreadLocal inline CPlain *fg_Tracked(bool _b)
{
	CPlain *pLocal = &fg_Hidden();
	if (_b)
		pLocal = nullptr;
	return pLocal; // C a tracked local whose reaching values are proven
}
DMibReturnsThreadLocal inline CPlain *fg_Untracked()
{
	CPlain *pLocal = &fg_Hidden();
	fg_Untrack(pLocal);
	return pLocal; // W a local that isn't tracked
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'fg_Untracked' is declared to return thread-local data of th{{.*}}
}
DMibReturnsThreadLocal inline CPlain *fg_Moved()
{
	CPlain *pLocal = &fg_Hidden();
	return NMib::fg_Move(pLocal); // C a recognised move
}
DMibReturnsThreadLocal inline CPlain const *fg_ConstAdded()
{
	return static_cast<CPlain const *>(&fg_Hidden()); // C a const-adding conversion
}
DMibReturnsThreadLocal inline CPlain *fg_ToBase()
{
	return static_cast<CPlain *>(&fg_HiddenDerived()); // C to a base
}
DMibReturnsThreadLocal inline CPlain *fg_Converted()
{
	return fg_Hidden(); // W what a conversion function gives
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'fg_Converted' is declared to return thread-local data of th{{.*}}
}
DMibReturnsThreadLocal inline CPlain *fg_Shared()
{
	return &g_Shared; // W
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'fg_Shared' is declared to return thread-local data of the t{{.*}}
}

// An annotated conversion function is a call of an annotated function, like
// TCThreadLocal::operator t_CData * (Malterlib's fg_DistributedAppThreadLocal).
struct CPerThreadPlain
{
	DMibReturnsThreadLocal operator CPlain * ();
};
CPerThreadPlain g_PerThreadPlain;
DMibReturnsThreadLocal inline CPlain &fg_ThroughConversion()
{
	return *g_PerThreadPlain; // C a conversion function declared so
}

// An explicit cast of a proven pointer to another pointer type designates the
// same storage (the platform slot cast from `void *`, f_GetJumpBuffer).
DMibReturnsThreadLocal void *fg_Slot();
void *fg_NotSlot();
DMibReturnsThreadLocal inline CPlain *fg_FromVoid()
{
	return (CPlain *)fg_Slot(); // C a C-style cast from `void *`
}
DMibReturnsThreadLocal inline CPlain *fg_StaticFromVoid()
{
	return static_cast<CPlain *>(fg_Slot()); // C
}
DMibReturnsThreadLocal inline char *fg_Reinterpreted()
{
	return reinterpret_cast<char *>(&fg_Hidden()); // C
}
DMibReturnsThreadLocal inline CDerived *fg_ToDerived()
{
	return static_cast<CDerived *>(&fg_Hidden()); // C to a derived class: the same storage
}
DMibReturnsThreadLocal inline CPlain *fg_CastOfUnproven()
{
	return (CPlain *)fg_NotSlot(); // W what is cast isn't proven
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'fg_CastOfUnproven' is declared to return thread-local data o{{.*}}
}
DMibReturnsThreadLocal inline CPlain *fg_ConstRemoved()
{
	return const_cast<CPlain *>(static_cast<CPlain const *>(&fg_Hidden())); // W a cast that removes const isn't followed
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'fg_ConstRemoved' is declared to return thread-local data of{{.*}}
}

// VERIFY-GRAMMAR E: what a callee declared DMibReturnsPart gives, given
// thread-local data, is thread-local data, by the declaration alone.
CPlain *fg_PartOf(DMibReturnsPart() CPlain *_p);
CPlain *fg_NotPart(CPlain *_p);
DMibReturnsThreadLocal inline CPlain *fg_ThroughPart()
{
	return fg_PartOf(&fg_Hidden()); // C
}
DMibReturnsThreadLocal inline CPlain *fg_ThroughNotPart()
{
	return fg_NotPart(&fg_Hidden()); // W not declared so
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'fg_ThroughNotPart' is declared to return thread-local data o{{.*}}
}
DMibReturnsThreadLocal inline CPlain *fg_PartOfShared()
{
	return fg_PartOf(&g_Shared); // W a part of what isn't thread-local data
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'fg_PartOfShared' is declared to return thread-local data of {{.*}}
}
CPlain *g_pKept;
void fg_KeepPart()
{
	g_pKept = fg_PartOf(&fg_Hidden()); // W thread-local data kept where any thread reads it
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: a pointer to thread-local data is stored in the variable 'g_{{.*}}
}
