// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// A closure in place has its body judged as the function's body, with the bindings that made it in place (ClosureBindings.h): a
// parameter is what the calls give it (also a call through a parameter of another local closure, in a generic one's
// instantiation), a captured pointer or iterator what the variable can hold when the closure is called, the result what the
// returns give to each call (also of `std::invoke`), a reference parameter what the closure leaves in it. What crosses a closure's
// boundary and can't be bound so is judged as at any boundary. W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
#include "mal250-in-place-std.h"
using namespace NMib::NConcurrency;
using CMap = NMib::NContainer::TCMap<int, int>;
struct CState { DMibActorEntries(Destroy) CMap m_Items; };
struct CEntry { int m_i; };

// A closure given to a local closure that hands it the collection.
struct CGiven : CPhaseActor
{
	DMibActorEntries(Destroy) CMap mp_M;
	CState mp_S;
	CMap mp_Other;
	NMib::NContainer::TCMap<int, CEntry> mp_L;
	DMibActorEntryCleared(mp_L) CEntry *mp_p = nullptr;
	void f_Reference() { auto l = [&](auto &&f) { f(mp_M); }; l([](CMap &r) { r.f_Clear(); }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:76: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
	void f_Pointer() { auto l = [&](auto &&f) { f(&mp_M); }; l([](CMap *p) { p->f_Clear(); }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:75: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
	void f_Iterator() { auto l = [&](auto &&f) { f(mp_M.f_GetIterator()); }; l([](CMap::CIterator It) { It.f_Remove(); }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:102: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without t{{.*}}
	void f_Named() { auto l = [&](auto &&f) { f(mp_M); }; auto g = [](CMap &r) { r.f_Clear(); }; l(g); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:79: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
	void f_Assigned() { auto l = [&](auto &&f) { f(mp_M); }; l([this](CMap &r) { r = CMap(); }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:79: warning: 'mp_M' is declared to lose entries only in Destroy, but it is assigned here without the authority of those pha{{.*}}
	void f_ClearedOnly() { auto l = [&](auto &&f) { f(mp_L); }; l([](auto &r) { r.f_Clear(); }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryClea{{.*}}
	void f_Holder() { auto l = [&](auto &&f) { f(mp_S); }; l([](CState &s) { s.m_Items.f_Clear(); }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:75: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without{{.*}}
	void f_Generic() { auto l = [&](auto &&f) { f(mp_M); }; l([&](auto &r) { r.f_Remove(1); }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:75: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without t{{.*}}
	void f_BesideIt() { auto k = [](auto &&g, auto &m) { g(m); }; k([](auto &m) { m.f_Remove(1); }, mp_M); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without t{{.*}}
	void f_Chain() { auto b = [&](CMap &r) { r.f_Clear(); }; auto a = [&](CMap &r) { b(r); }; a(mp_M); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
	void f_Pack() { auto l = [&](auto &&...f) { (f(mp_M), ...); }; l([](CMap &r) { r.f_Clear(); }, [](CMap &) {}); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
	void f_InGeneric() { auto mk = [&](auto x) { auto in = [](CMap &r) { r.f_Clear(); }; auto l = [&](auto &&f) { f(mp_M); }; l(in); }; mk(1); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:71: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
	void f_WhereWritten() { [&](auto &&f) { f(mp_M); }([](CMap &r) { r.f_Clear(); }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on{{.*}}
	bool f_Reads() { auto l = [&](auto &&f) { return f(mp_M); }; return l([](CMap &r) { return r.f_FindEqual(1) != nullptr; }); } // C
	void f_Const() { auto l = [&](auto &&f) { f(mp_M); }; l([](CMap const &r) { (void)r.f_FindEqual(1); }); } // C
	void f_OtherMap() { auto l = [&](auto &&f) { f(mp_Other); }; l([](CMap &r) { r.f_Clear(); }); } // C
	void f_ClearedBeside() { auto l = [&](auto &&f) { f(mp_L); }; l([this](auto &r) { mp_p = nullptr; r.f_Clear(); }); } // C
	DMibActorPhase(Destroy) void fp_Reference() { auto l = [&](auto &&f) { f(mp_M); }; l([](CMap &r) { r.f_Clear(); }); } // C
	DMibActorPhase(Destroy) void fp_Iterator() { auto l = [&](auto &&f) { f(mp_M.f_GetIterator()); }; l([](CMap::CIterator It) { It.f_Remove(); }); } // C
	DMibActorPhase(Destroy) void fp_BesideIt() { auto k = [](auto &&g, auto &m) { g(m); }; k([](auto &m) { m.f_Remove(1); }, mp_M); } // C
	DMibActorPhase(Destroy) void fp_Chain() { auto b = [&](CMap &r) { r.f_Clear(); }; auto a = [&](CMap &r) { b(r); }; a(mp_M); } // C
	DMibActorPhase(Destroy) void fp_TwoMaps() { auto l = [&](CMap &r) { r.f_Clear(); }; l(mp_M); l(mp_Other); } // C
};

// The parameter of a closure bound to a member that a pointer is cleared with.
struct CCleared : CPhaseActor
{
	NMib::NContainer::TCMap<int, CEntry> mp_L;
	DMibActorEntryCleared(mp_L) CEntry *mp_p = nullptr;
	void f_Removes() { auto l = [&](decltype(mp_L) &_r) { _r.f_Remove(1); }; l(mp_L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryClea{{.*}}
	void f_Assigns() { auto l = [&](decltype(mp_L) &_r) { _r = {}; }; l(mp_L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryClea{{.*}}
	void f_Captured() { auto &r = mp_L; auto l = [&] { r.f_Remove(1); }; l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryClea{{.*}}
	void f_AnotherObject(CCleared &_Other) { auto l = [&](decltype(mp_L) &_r) { mp_p = nullptr; _r.f_Remove(1); }; l(_Other.mp_L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:94: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryClea{{.*}}
	void f_Before() { auto l = [&](decltype(mp_L) &_r) { mp_p = nullptr; _r.f_Remove(1); }; l(mp_L); } // C
	void f_After() { auto l = [&](decltype(mp_L) &_r) { _r.f_Remove(1); mp_p = nullptr; }; l(mp_L); } // C
	void f_CapturedBefore() { auto &r = mp_L; auto l = [&] { mp_p = nullptr; r.f_Remove(1); }; l(); } // C
};

// (What a captured variable can hold where the closure is called, and what a closure leaves in one it is lent.)
struct CCaptured : CPhaseActor
{
	DMibActorEntries(Destroy) CMap mp_M;
	void f_Repointed() { CMap L; CMap *p = &L; auto l = [&] { p->f_Clear(); }; p = &mp_M; l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
	void f_IteratorAssigned() { CMap L; auto It = L.f_GetIterator(); auto l = [&] { It.f_Remove(); }; It = mp_M.f_GetIterator(); l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without t{{.*}}
	void f_OutPointer() { auto l = [&](CMap *&o_p) { o_p = &mp_M; }; CMap *p = nullptr; l(p); p->f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:92: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
	void f_OutIterator() { auto l = [&](CMap::CIterator &o_It) { o_It = mp_M.f_GetIterator(); }; CMap::CIterator It; l(It); It.f_Remove(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:122: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without t{{.*}}
	void f_OutThenCaptured() { CMap L; CMap *p = &L; auto a = [&](CMap *&o_p) { o_p = &mp_M; }; a(p); auto l = [&] { p->f_Clear(); }; l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:115: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
	void f_Conditional(bool _b) { CMap L; CMap *p = _b ? &mp_M : &L; auto l = [&] { p->f_Clear(); }; l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
	void f_ConditionalGiven(bool _b) { CMap L; auto l = [&](CMap *p) { p->f_Clear(); }; l(_b ? &mp_M : &L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
	void f_Copied() { CMap *p = &mp_M; CMap *q = p; auto l = [&] { q->f_Clear(); }; l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
	void f_Own() { CMap L; CMap *p = &L; auto l = [&] { p->f_Clear(); }; l(); } // C
	void f_OwnIterator() { CMap L; auto It = L.f_GetIterator(); auto l = [&] { It.f_Remove(); }; l(); } // C
	void f_Replaced() { CMap L; CMap *p = &mp_M; p = &L; auto l = [&] { p->f_Clear(); }; l(); } // C: what it held is replaced before
	DMibActorPhase(Destroy) void fp_Repointed() { CMap L; CMap *p = &L; auto l = [&] { p->f_Clear(); }; p = &mp_M; l(); } // C
	DMibActorPhase(Destroy) void fp_IteratorAssigned() { CMap L; auto It = L.f_GetIterator(); auto l = [&] { It.f_Remove(); }; It = mp_M.f_GetIterator(); l(); } // C
	DMibActorPhase(Destroy) void fp_OutPointer() { CMap *p = nullptr; auto a = [&](CMap *&o_p) { o_p = &mp_M; }; a(p); p->f_Clear(); } // C
};

// (What a closure gives back, to a call of it or of a function that gives back what it does.)
struct CResult : CPhaseActor
{
	DMibActorEntries(Destroy) CMap mp_M;
	CMap mp_Other;
	NMib::NFunction::TCFunction<void ()> mp_f;
	void f_Iterator() { auto l = [&] { return mp_M.f_GetIterator(); }; l().f_Remove(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without t{{.*}}
	void f_IteratorGiven() { auto l = [&](CMap::CIterator _It) { ++_It; return _It; }; l(mp_M.f_GetIterator()).f_Remove(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:85: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without t{{.*}}
	void f_OneOfTwo(bool _b) { CMap L; auto l = [&] { return _b ? &mp_M : &L; }; l()->f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:79: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
	void f_Invoked() { std::invoke([&]() -> auto & { return mp_M; }).f_Remove(1); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without t{{.*}}
	void f_InvokedBound() { auto &r = std::invoke([&]() -> auto & { return mp_M; }); r.f_Remove(1); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without t{{.*}}
	void f_InInitCapture() { mp_f = [f = [&]() -> CMap & { return mp_M; }] { f(); }; } // W: that closure lives in one that leaves
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: 'mp_M' is declared to lose entries only in Destroy, but it is returned here by 'operator()', which doesn't dec{{.*}}
	void f_GivenBack() { auto l = [&](CMap &r) -> CMap & { return r; }; l(mp_Other).f_Clear(); (void)l(mp_M).f_FindEqual(1); } // C: each call gives back its own
	DMibActorPhase(Destroy) void fp_Iterator() { auto l = [&] { return mp_M.f_GetIterator(); }; l().f_Remove(); } // C
	DMibActorPhase(Destroy) void fp_OneOfTwo(bool _b) { CMap L; auto l = [&] { return _b ? &mp_M : &L; }; l()->f_Clear(); } // C
	DMibActorPhase(Destroy) void fp_Invoked() { std::invoke([&]() -> auto & { return mp_M; }).f_Remove(1); } // C
};
