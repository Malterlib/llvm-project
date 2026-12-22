// RUN: %check_clang_tidy -std=c++20-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', KeptConstParameters: true}}" -- -I %S/Inputs

// A closure kept in a list that ends before what it refers to (7.5.2), with the framework's own declarations of its vector, its linked list
// and its function object, as probe p157 of the real tree has them; a holder that is a local of a closure written in the operand of a
// `co_await`; a pointer that a closure changes in its own copy. W is a defect, C is right.

#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
#include "malterlib-not-given-back.h"
using namespace NMib::NConcurrency;
namespace std { template <typename T> struct initializer_list { T const *m_p; __SIZE_TYPE__ m_n; }; }
#ifndef DMibRunsGivenFunctionBeforeCompletion
#define DMibRunsGivenFunctionBeforeCompletion [[clang::annotate("malterlib-runs-given-function-before-completion")]]
#endif
using umint = unsigned long; template <typename T> struct TCConstruct { };
namespace NReal::NFunction {
template <typename F> struct TCFunction { ~TCFunction(); TCFunction(); TCFunction(TCFunction const &_fOther) = default; TCFunction(TCFunction &&_fOther) = default; template <typename G> requires (!__is_same(__remove_cvref(G), TCFunction)) TCFunction(DMibKeepsArgument G &&_Function) { (void)_Function; } TCFunction &operator = (TCFunction const &_fOther) = default; TCFunction &operator = (TCFunction &&_fOther) = default; template <typename G> requires (!__is_same(__remove_cvref(G), TCFunction)) TCFunction &operator = (DMibKeepsArgument G &&_Function) { (void)_Function; return *this; } void operator () () const; void *mp_p; };
}
namespace NReal::NContainer {
template <typename t_CData> struct DMibEntryContainer(t_CData) TCVector
{
	TCVector() noexcept; ~TCVector(); TCVector(TCVector const &_Source); TCVector(TCVector &_Source); TCVector(TCVector &&_Source); TCVector &operator = (TCVector const &_Source); TCVector &operator = (TCVector &_Source); TCVector &operator = (TCVector &&_Source);
	DMibRemovesEntries DMibReturnsPart() t_CData &f_Insert(); DMibRemovesEntries DMibReturnsPart() t_CData &f_Insert(t_CData const &_Data); DMibRemovesEntries DMibReturnsPart() t_CData &f_Insert(t_CData &_Data);
	DMibRemovesEntries t_CData &f_Insert(DMibKeepsArgument t_CData &&_Data);
	template <typename C> DMibRemovesEntries DMibReturnsPart() t_CData &f_Insert(TCConstruct<C> &&_CreateParams); DMibRemovesEntries DMibReturnsPart() t_CData *f_Insert(std::initializer_list<t_CData> const &_Elements); DMibRemovesEntries DMibReturnsPart() t_CData *f_Insert(t_CData const *_pData, umint _Len = 1);
	DMibGivesEntry DMibReturnsPart() t_CData &f_GetFirst(); DMibGivesEntry DMibReturnsPart() t_CData &operator [] (umint _Index); DMibReturnsPart() t_CData *f_GetArray(); umint f_GetLen() const; DMibRemovesEntries void f_SetLen(umint _Len); DMibRemovesEntries void f_Clear();
	t_CData *mp_p;
};
template <typename t_CData> struct DMibEntryContainer(t_CData) TCLinkedList
{
	struct CIterator { CIterator(); CIterator(TCLinkedList &_Map); t_CData *f_GetCurrent() const; operator t_CData * () const; t_CData *operator -> () const; DMibKeepsEntries void operator ++ (); TCLinkedList *mp_pLinkedList; };
	TCLinkedList(); ~TCLinkedList(); TCLinkedList(TCLinkedList const &_Other); TCLinkedList(TCLinkedList &&_Other);
	DMibAddsEntry DMibReturnsPart() t_CData &f_Insert(t_CData &_ToInsert); DMibAddsEntry t_CData &f_Insert(DMibKeepsArgument t_CData &&_ToInsert); DMibAddsEntry DMibReturnsPart() t_CData &f_Insert(t_CData const &_ToInsert); DMibAddsEntry DMibReturnsPart() t_CData &f_Insert();
	DMibGivesEntry DMibReturnsPart() t_CData &f_GetFirst(); DMibGivesEntry CIterator f_GetIterator(); bool f_IsEmpty() const; DMibRemovesEntries void f_Remove(t_CData &_ToRemove); void *mp_p;
};
}
using RF = NReal::NFunction::TCFunction<void ()>; using V = NReal::NContainer::TCVector<RF>; using LL = NReal::NContainer::TCLinkedList<RF>;
struct CState { CState(); CState(CState const &); ~CState(); void f_Use(); bool m_b; }; bool fg_C();
template <typename F> struct TCKeep { F m_f; TCKeep(DMibKeepsArgument F const &_f) : m_f(_f) {} ~TCKeep() {} };
template <typename F> TCFuture<int> fg_Before(DMibRunsGivenFunctionBeforeCompletion F &&_f) { _f(); co_return 0; } template <typename F> decltype(auto) fg_InPl(DMibRunsGivenFunctionInPlace F &&_f) { return _f(); }
struct CStrV { CStrV(); CStrV(CStrV const &); ~CStrV(); DMibReturnsPart() char const *f_GetStr() const; char *m_p; }; char const *fg_Of(DMibReturnsPart() CStrV &o_v); inline char g_c; struct CLocalKeeper { template <typename F> CLocalKeeper(DMibKeepsArgument F &&_f) { (void)_f; } ~CLocalKeeper(); void f_Run(); void *m_p; };
void a01() { CState s; V v; v.f_Insert([&s] { s.f_Use(); }); v[0](); } // C a later list, an element run (reported as on the pushed head until 7.2.1g: R248)
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a02() { CState s; V v; v.f_Insert([&s] { s.f_Use(); }); v.f_GetFirst()(); } // C its first (reported as on the pushed head until 7.2.1g: R248)
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a03() { CState s; V v; { V w; w.f_Insert([&s] { s.f_Use(); }); w[0](); } } // C in an inner block (reported as on the pushed head until 7.2.1g: R248)
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a04(CState *_p) { CState s; V v; v.f_Insert([_p, &s] { s.f_Use(); }); } // C another capture beside (reported as on the pushed head until 7.2.1g: R248)
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
struct CT { CState m_s; void a05() { CState s; V v; v.f_Insert([this, &s] { s.f_Use(); m_s.f_Use(); }); } }; // C this beside (reported as on the pushed head until 7.2.1g: R248)
// CHECK-MESSAGES: :[[@LINE-1]]:72: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a06() { CState s; V v; auto fAdd = [&] { v.f_Insert([&s] { s.f_Use(); }); }; fAdd(); v[0](); } // C added by a closure
void a07() { CState s; V v; for (auto *p = v.f_GetArray(), *e = p + v.f_GetLen(); p != e; ++p) *p = [&] { s.f_Use(); }; } // C assigned to each by a pointer (reported as on the pushed head until 7.2.1g: R248)
// CHECK-MESSAGES: :[[@LINE-1]]:102: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a08() { CState s; V v; auto *p = v.f_GetArray(); *p = [&] { s.f_Use(); }; } // C to the first by a pointer (reported as on the pushed head until 7.2.1g: R248)
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a09() { CState s; V v; for (umint i = 0; i < v.f_GetLen(); ++i) v[i] = [&] { s.f_Use(); }; } // C by an index (reported as on the pushed head until 7.2.1g: R248)
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a10() { CState s; LL v; v.f_Insert([&s] { s.f_Use(); }); while (!v.f_IsEmpty()) { auto &f = v.f_GetFirst(); f(); v.f_Remove(f); } } // C a linked list, run and removed (reported as on the pushed head until 7.2.1g: R248)
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a11() { CState s; LL v; v.f_Insert([&s] { s.f_Use(); }); for (auto i = v.f_GetIterator(); i; ++i) (*i)(); } // C by its iterator (reported as on the pushed head until 7.2.1g: R248)
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void b01() { V v; CState s; v.f_Insert([&s] { s.f_Use(); }); } // W the list first
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
V b02() { CState s; V v; v.f_Insert([&s] { s.f_Use(); }); return v; } // W returned
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void b03(V &_o) { CState s; V v; v.f_Insert([&s] { s.f_Use(); }); _o = static_cast<V &&>(v); } // W moved out
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void b04() { CState s; static V v; v.f_Insert([&s] { s.f_Use(); }); } // W static
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 's' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:49: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void b05(V &_o) { CState s; _o.f_Insert([&s] { s.f_Use(); }); } // W the caller's
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 's' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:43: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
V b06() { CState s; V v; for (auto *p = v.f_GetArray(), *e = p + v.f_GetLen(); p != e; ++p) *p = [&] { s.f_Use(); }; return v; } // W assigned by a pointer, returned
// CHECK-MESSAGES: :[[@LINE-1]]:99: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void b07() { V v; CState s; for (auto *p = v.f_GetArray(), *e = p + v.f_GetLen(); p != e; ++p) *p = [&] { s.f_Use(); }; } // W assigned by a pointer, the list first
// CHECK-MESSAGES: :[[@LINE-1]]:102: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void b08(RF &_o) { CState s; V v; auto *p = v.f_GetArray(); if (fg_C()) p = &_o; *p = [&] { s.f_Use(); }; } // W it can be the caller's
// CHECK-MESSAGES: :[[@LINE-1]]:87: warning: 's' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:88: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void b09() { LL v; CState s; v.f_Insert([&s] { s.f_Use(); }); } // W the linked list first
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// The holder is a local of a closure: it ends with the call.
TCFuture<int> c01() { CState s; co_await fg_Before([=]() mutable { TCKeep k([&] { s.f_Use(); }); (void)k; }); co_return 0; } // C in the operand of a co_await, of its copy
TCFuture<int> c02() { CState s; co_await fg_Before([&] { TCKeep k([&] { s.f_Use(); }); (void)k; }); co_return 0; } // C of the local
TCFuture<int> c03() { CState s; co_await fg_Before([&, c = &s] { TCKeep k([&] { (*c).f_Use(); }); (void)k; }); co_return 0; } // C by a pointer
TCFuture<int> c04() { CState s; co_await [&]() -> TCFuture<int> { TCKeep k([&] { s.f_Use(); }); (void)k; co_return 0; }(); co_return 0; } // C a coroutine called there
TCFuture<int> d01() { CState s; co_await fg_Before([&] { static TCKeep k([&] { s.f_Use(); }); (void)k; }); co_return 0; } // W static
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: 's' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:75: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
TCFuture<int> d02(V &_o) { CState s; co_await fg_Before([&] { V v; v.f_Insert([&] { s.f_Use(); }); _o = static_cast<V &&>(v); }); co_return 0; } // W moved out
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
TCFuture<int> d03() { V o; { CState s; co_await fg_Before([&] { V v; v.f_Insert([&] { s.f_Use(); }); o = static_cast<V &&>(v); }); } co_return 0; } // W moved to a list that ends later
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
TCFuture<int> d04() { V o; { CState s; o = co_await [&]() -> TCFuture<V> { V v; v.f_Insert([&] { s.f_Use(); }); co_return v; }(); } co_return 0; } // W returned
// CHECK-MESSAGES: :[[@LINE-1]]:93: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// What a closure assigns to its own copy of a pointer isn't in the pointer.
void e01() { CStrV v; char const *p = nullptr; CLocalKeeper k([=]() mutable { p = fg_Of(v); g_c = *p; }); k.f_Run(); } // C both are the closure's
void e02() { CStrV v; char const *p = nullptr; CLocalKeeper k([&, c = v]() mutable { p = fg_Of(c); g_c = *p; }); k.f_Run(); } // C to the closure's own string
void e03() { CLocalKeeper *q; { CStrV v; char const *p = fg_Of(v); q = new CLocalKeeper([=] { g_c = *p; }); } q->f_Run(); } // W the pointer had it before
// CHECK-MESSAGES: :[[@LINE-1]]:72: warning: 'v' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scop{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:89: warning: 'v' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:90: warning: 'v' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void e04(CLocalKeeper *&_o) { CStrV v; char const *p = nullptr; [&] { p = fg_Of(v); }(); _o = new CLocalKeeper([=] { g_c = *p; }); } // W assigned by reference, then copied
// CHECK-MESSAGES: :[[@LINE-1]]:95: warning: 'v' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:112: warning: 'v' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:113: warning: 'v' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void e05(CLocalKeeper *&_o) { CStrV v; char const *p = nullptr; [&, p]() mutable { p = fg_Of(v); _o = new CLocalKeeper([=] { g_c = *p; }); }(); } // W copied out of the closure's own copy
// CHECK-MESSAGES: :[[@LINE-1]]:103: warning: 'v' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:120: warning: 'v' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:121: warning: 'v' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
