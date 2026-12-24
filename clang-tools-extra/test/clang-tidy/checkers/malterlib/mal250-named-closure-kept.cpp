// RUN: %check_clang_tidy -std=c++20-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', KeptConstParameters: true}}" -- -I %S/Inputs

// A named closure that is given to a holder made before it (7.5.2): the holder has a copy, so it has to end before what the closure refers
// to, not before the name (R251, R255). W is a defect, C is right.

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
// A named closure that is given to a holder: the holder has a copy of it, and ends before what it refers to or not.
struct CHd { CHd(); CHd(CHd const &); ~CHd(); CHd &operator = (CHd const &); void f_Set(DMibKeepsArgument RF const &_f); void f_SetIt(DMibKeepsArgument RF const *_pF); RF m_f; }; struct CPar { RF m_f; }; inline CHd g_h; struct CKRef { template <typename F> void f_Keep(F const &_f) { m_p = &_f; } void *m_p; };
void f01() { [&] { CState s; CHd b; auto f = [&] { s.f_Use(); }; b.f_Set(f); }(); } // C made after the holder, on the spot (reported: what is kept is a reference to a closure that ends first)
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void f02() { CState s; CHd b; auto f = [&] { s.f_Use(); }; b.f_Set(f); } // C in the function itself (reported as on the pushed head until 7.2.1g: R248)
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void f03() { CState s; CHd b; { auto f = [&] { s.f_Use(); }; b.f_Set(f); } } // C in an inner block (reported as on the pushed head until 7.2.1g: R248)
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void f04() { CState s; V v; auto f = [&] { s.f_Use(); }; v.f_Insert(f); } // C into a list (reported as on the pushed head until 7.2.1g: R248)
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void f05() { CState s; CPar b; auto f = [&] { s.f_Use(); }; b.m_f = f; } // C a member assigned (reported as on the pushed head until 7.2.1g: R248)
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void f06() { CState s; V v; for (int i = 0; i < 2; ++i) { auto f = [&] { s.f_Use(); }; v.f_Insert(f); } } // C a loop's (reported as on the pushed head until 7.2.1g: R248)
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void f07() { CState s; CHd b; auto f = [&] { s.f_Use(); }; RF g = f; b.f_SetIt(&g); } // W the address of a function object that ends first
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:80: warning: 'g' ends with its scope, but what refers to it is kept here {{.*}}
void g01() { [&] { CHd b; CState s; auto f = [&] { s.f_Use(); }; b.f_Set(f); }(); } // W the holder first
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void g02() { [&] { CState s; CHd b; auto f = [&] { s.f_Use(); }; b.f_Set(f); g_h = b; }(); } // W copied out
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void g03() { [&] { CState s; static CHd b; auto f = [&] { s.f_Use(); }; b.f_Set(f); }(); } // W static
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:81: warning: 's' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
CHd g04() { CState s; CHd b; auto f = [&] { s.f_Use(); }; b.f_Set(f); return b; } // W returned
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void g05() { CHd b; { CState s; auto f = [&] { s.f_Use(); }; b.f_Set(f); } } // W the holder in the outer block
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:70: warning: 's' ends with its scope, but what refers to it is kept here in 'b', which is declared in a scop{{.*}}
void g06(CHd &_o) { CState s; auto f = [&] { s.f_Use(); }; _o.f_Set(f); } // W the caller's
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:69: warning: 's' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void g07() { CState s; CHd b; CState t; auto f = [&] { s.f_Use(); t.f_Use(); }; b.f_Set(f); } // W one of two ends first
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:51: warning: 't' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void h01() { CState s; CState t; V v; auto *p = v.f_GetArray(); auto f = [&] { s.f_Use(); }; if (fg_C()) p = p + 1; *p = f; } // C through a pointer that is assigned (reported as on the pushed head until 7.2.1g: R248)
// CHECK-MESSAGES: :[[@LINE-1]]:75: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void h02(CState *_p) { V v; CState *q = _p; auto f = [q] { q->f_Use(); }; if (fg_C()) q = _p + 1; v.f_Insert(f); } // C a copied pointer
