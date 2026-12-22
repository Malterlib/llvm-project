// RUN: %check_clang_tidy -std=c++20-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', KeptConstParameters: true}}" -- -I %S/Inputs

// A named closure that is given to what keeps its argument: what is told to have a copy (by value, DMibKeepsCopyOfArgument, a listed
// function object made of it) ends before what the closure refers to; anything else can have the address of the closure itself, and has to
// end before the name too. W is a defect, C is right.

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
	DMibGivesEntry DMibReturnsPart() t_CData &f_GetFirst(); DMibGivesEntry DMibReturnsPart() t_CData &operator [] (umint _Index); DMibReturnsPart() t_CData *f_GetArray(); DMibReturnsPart() t_CData const *f_GetArray() const; umint f_GetLen() const; DMibRemovesEntries void f_SetLen(umint _Len); DMibRemovesEntries void f_Clear();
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
struct CS { int m_n; void f_Set(int _n); int f_Get() const; CS *m_pN; };
struct CK3 { template <typename F> void f_C(DMibKeepsArgument F const &_f) { m_p = &_f; } template <typename F> void f_L(DMibKeepsArgument F &_f) { m_p = &_f; } template <typename F> void f_R(DMibKeepsArgument F &&_f) { m_p = &_f; } template <typename F> void f_CC(DMibKeepsCopyOfArgument F const &_f) { m_f = _f; } template <typename F> void f_LC(DMibKeepsCopyOfArgument F &_f) { m_f = _f; } template <typename F> void f_V(DMibKeepsArgument F _f) { m_f = _f; } template <typename F> CK3 &operator = (DMibKeepsArgument F &_f) { m_p = &_f; return *this; } void f_Run(); void const *m_p; RF m_f; ~CK3(); };
struct CWrap { template <typename F> CWrap(DMibKeepsArgument F const &_f) : m_p(&_f) {} void const *m_p; }; struct CHoldsWrap { void f_Set(DMibKeepsArgument CWrap const &_w); ~CHoldsWrap(); void *m_p; }; struct CHoldsFn { void f_Set(DMibKeepsArgument RF const &_f); void f_SetV(DMibKeepsArgument RF _f); ~CHoldsFn(); RF m_f; };
void k01() { CS S; CK3 H; auto c = [&] { S.f_Set(1); }; H.f_C(c); } // W kept by a const reference, later
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void k02() { CS S; CK3 H; { auto c = [&] { S.f_Set(1); }; H.f_C(c); } H.f_Run(); } // W kept by a const reference, in an inner scope
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void k03() { CS S; auto c = [&] { S.f_Set(1); }; CK3 H; H.f_C(c); } // C kept by a const reference, earlier
void k04() { CK3 H; { CS S; auto c = [&] { S.f_Set(1); }; H.f_C(c); } H.f_Run(); } // W kept by a const reference, an earlier holder
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:65: warning: 'S' ends with its scope, but what refers to it is kept here in 'H', which is declared in a scop{{.*}}
void k05() { CS S; CK3 H; auto c = [&] { S.f_Set(1); }; H.f_L(c); } // W a reference kept, later
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void k06() { CS S; CK3 H; { auto c = [&] { S.f_Set(1); }; H.f_L(c); } H.f_Run(); } // W a reference kept, in an inner scope
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void k07() { CS S; auto c = [&] { S.f_Set(1); }; CK3 H; H.f_L(c); } // C a reference kept, earlier
void k08() { CK3 H; { CS S; auto c = [&] { S.f_Set(1); }; H.f_L(c); } H.f_Run(); } // W a reference kept, an earlier holder
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:65: warning: 'S' ends with its scope, but what refers to it is kept here in 'H', which is declared in a scop{{.*}}
void k09() { CS S; CK3 H; auto c = [&] { S.f_Set(1); }; H.f_R(c); } // W a forwarding reference kept, later
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void k10() { CS S; CK3 H; { auto c = [&] { S.f_Set(1); }; H.f_R(c); } H.f_Run(); } // W a forwarding reference kept, in an inner scope
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void k11() { CS S; auto c = [&] { S.f_Set(1); }; CK3 H; H.f_R(c); } // C a forwarding reference kept, earlier
void k12() { CK3 H; { CS S; auto c = [&] { S.f_Set(1); }; H.f_R(c); } H.f_Run(); } // W a forwarding reference kept, an earlier holder
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:65: warning: 'S' ends with its scope, but what refers to it is kept here in 'H', which is declared in a scop{{.*}}
void k13() { CS S; CK3 H; auto c = [&] { S.f_Set(1); }; H = c; } // known, a DEFECT that is silent: an assignment that keeps a reference, later
void k14() { CS S; CK3 H; { auto c = [&] { S.f_Set(1); }; H = c; } H.f_Run(); } // W an assignment that keeps a reference, in an inner scope
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void k15() { CS S; auto c = [&] { S.f_Set(1); }; CK3 H; H = c; } // C an assignment that keeps a reference, earlier
void k16() { CK3 H; { CS S; auto c = [&] { S.f_Set(1); }; H = c; } H.f_Run(); } // W an assignment that keeps a reference, an earlier holder
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:63: warning: 'S' ends with its scope, but what refers to it is kept here in 'H', which is declared in a scop{{.*}}
void k17() { CS S; CK3 H; auto c = [&] { S.f_Set(1); }; H.f_CC(c); } // C a declared copy, later (reported as on the pushed head until 7.2.1g: R248)
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void k18() { CS S; CK3 H; { auto c = [&] { S.f_Set(1); }; H.f_CC(c); } H.f_Run(); } // C a declared copy, in an inner scope (reported as on the pushed head until 7.2.1g: R248)
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void k19() { CS S; auto c = [&] { S.f_Set(1); }; CK3 H; H.f_CC(c); } // C a declared copy, earlier (reported as on the pushed head until 7.2.1g: R248)
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void k20() { CK3 H; { CS S; auto c = [&] { S.f_Set(1); }; H.f_CC(c); } H.f_Run(); } // W a declared copy, an earlier holder
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void k21() { CS S; CK3 H; auto c = [&] { S.f_Set(1); }; H.f_LC(c); } // C a declared copy by a reference, later (reported as on the pushed head until 7.2.1g: R248)
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void k22() { CS S; CK3 H; { auto c = [&] { S.f_Set(1); }; H.f_LC(c); } H.f_Run(); } // C a declared copy by a reference, in an inner scope (reported as on the pushed head until 7.2.1g: R248)
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void k23() { CS S; auto c = [&] { S.f_Set(1); }; CK3 H; H.f_LC(c); } // C a declared copy by a reference, earlier (reported as on the pushed head until 7.2.1g: R248)
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void k24() { CK3 H; { CS S; auto c = [&] { S.f_Set(1); }; H.f_LC(c); } H.f_Run(); } // W a declared copy by a reference, an earlier holder
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void m01() { CS S; CK3 H; { auto c = [&] { S.f_Set(1); }; H.f_V(c); } H.f_Run(); } // C by value, in an inner scope
void m02() { CK3 H; { CS S; auto c = [&] { S.f_Set(1); }; H.f_V(c); } H.f_Run(); } // W by value, an earlier holder
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:65: warning: 'S' ends with its scope, but what refers to it is kept here in 'H', which is declared in a scop{{.*}}
void m03() { CS S; CHoldsFn H; { auto c = [&] { S.f_Set(1); }; H.f_Set(c); } } // C a listed function object made of it (reported as on the pushed head until 7.2.1g: R248)
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void m04() { CS S; CHoldsFn H; { auto c = [&] { S.f_Set(1); }; H.f_SetV(c); } } // C the same by value (reported as on the pushed head until 7.2.1g: R248)
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void m05() { CS S; V v; { auto c = [&] { S.f_Set(1); }; v.f_Insert(c); } } // C into the framework's list (reported as on the pushed head until 7.2.1g: R248)
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void m06() { CS S; CHoldsWrap H; { auto c = [&] { S.f_Set(1); }; H.f_Set(c); } } // W an object made of it that isn't listed can hold its address
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
