// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', KeptConstParameters: true}}" -- -fblocks -I %S/Inputs

// DMibKeepsEntries on a parameter: what a call of such a function is judged by, and where the word can hold no body. W: reported; C: clean.
// The same through the framework's range loop: free functions that declare that they keep every entry of the container they are given where
// it is (DMibKeepsEntries on the parameter), asked as the object of a member function. W is a defect, C is right.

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
// The framework's functions of the range loop: free functions, one for the vector and one for any other container.
namespace NReal::NContainer {
struct CIteratorEndSentinel { template <typename C> constexpr friend bool operator == (DMibNotGivenBack C &_Container, CIteratorEndSentinel const &_EndSentinel) noexcept { return !_Container; } };
template <typename C> constexpr auto begin(DMibKeepsEntries C &&_Container) -> decltype(_Container.f_GetIterator()) { return _Container.f_GetIterator(); }
template <typename C> constexpr CIteratorEndSentinel end(DMibKeepsEntries C &&_Container) requires requires { _Container.f_GetIterator(); } { return {}; }
template <typename T> constexpr T *begin(DMibReturnsPart() DMibKeepsEntries TCVector<T> &_Container) { return _Container.f_GetArray(); }
template <typename T> constexpr T *end(DMibReturnsPart() DMibKeepsEntries TCVector<T> &_Container) { return _Container.f_GetArray() + _Container.f_GetLen(); }
template <typename T> constexpr T const *begin(DMibReturnsPart() DMibKeepsEntries TCVector<T> const &_Container) { return _Container.f_GetArray(); }
template <typename T> constexpr T const *end(DMibReturnsPart() DMibKeepsEntries TCVector<T> const &_Container) { return _Container.f_GetArray() + _Container.f_GetLen(); }
}
template <typename C> void fg_Undeclared(C &&_c); template <typename C> void fg_Declared(DMibKeepsEntries C &&_c) { for (auto &f : _c) f(); }
template <typename C> void fg_Beside(DMibKeepsEntries C &&_c, V &_o); extern V g_v; template <typename C, typename F> TCFuture<int> fg_Each(DMibKeepsEntries C &&_c, DMibRunsGivenFunctionBeforeCompletion F &&_f) { for (auto &x : _c) co_await _f(x); co_return 0; }
struct CDV : V { int m_x; }; struct CHV { V m_v; }; void fg_KD(DMibKeepsEntries CDV &_c); void fg_UD(CDV &_c); void fg_KH(DMibKeepsEntries CHV &_c); void fg_UH(CHV &_c); void fg_KV(DMibKeepsEntries V &_c); void fg_KP(DMibKeepsEntries V *_c); void fg_KDV(DMibKeepsEntries V &_c); extern V g_v2; extern RF g_fn2; inline void fg_BD(DMibKeepsEntries CDV &_c) { g_fn2 = _c[0]; } inline void fg_BD2(DMibKeepsEntries CDV &_c) { _c.f_Clear(); } struct CVB { virtual void f_K(DMibKeepsEntries V &_c); }; struct CVD : CVB { void f_K(V &_c) override { g_fn2 = _c[0]; } }; struct CSp { RF *m_p; int m_n; RF *f_GetIterator(); }; void fg_KS(DMibKeepsEntries CSp &_c); inline auto g_lKeep = [](DMibKeepsEntries V &_c) { g_fn2 = _c[0]; };
// CHECK-MESSAGES: :[[@LINE-1]]:145: warning: '_c' is declared to keep the entries of the container it is given (DMibKeepsEntries), but 'CHV &' is no reference or pointer to a container,{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:366: warning: '_c' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:422: warning: '_c' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Clear' here (names rule N1a) [ma{{.*}}
// CHECK-MESSAGES: :[[@LINE-4]]:550: warning: '_c' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
// CHECK-MESSAGES: :[[@LINE-5]]:650: warning: '_c' is declared to keep the entries of the container it is given (DMibKeepsEntries), but 'CSp &' is no reference or pointer to a container,{{.*}}
// CHECK-MESSAGES: :[[@LINE-6]]:714: warning: '_c' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
template <typename T> struct TCLst { T m_a[4]; T &operator [] (int); void f_Add(DMibKeepsArgument T &&_t); ~TCLst(); }; using PV = TCLst<RF>; void fg_KN(DMibKeepsEntries PV &_c); void fg_UN(PV &_c); inline void fg_KNb(DMibKeepsEntries PV &_c) { g_fn2 = _c.m_a[0]; }
// CHECK-MESSAGES: :[[@LINE-1]]:175: warning: '_c' is declared to keep the entries of the container it is given (DMibKeepsEntries), but 'PV &' (aka 'TCLst<NReal::NFunction::TCFunction<vo{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:240: warning: '_c' is declared to keep the entries of the container it is given (DMibKeepsEntries), but 'PV &' (aka 'TCLst<NReal::NFunction::TCFunction<vo{{.*}}

void x01() { CState s; CDV v; auto fA = [&] { v.f_Insert([&s] { s.f_Use(); }); }; fA(); fg_UD(v); } // W derived: undeclared
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stor{{.*}}
void x02() { CState s; CDV v; auto fA = [&] { v.f_Insert([&s] { s.f_Use(); }); }; fA(); fg_KD(v); } // C  derived: declared
void x03() { CState s; CHV v; auto fA = [&] { v.m_v.f_Insert([&s] { s.f_Use(); }); }; fA(); fg_UH(v); } // W a class that has one: undeclared
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stor{{.*}}
void x04() { CState s; CHV v; auto fA = [&] { v.m_v.f_Insert([&s] { s.f_Use(); }); }; fA(); fg_KH(v); } // W  a class that has one: declared
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stor{{.*}}
void x05() { CState s; V v; auto fA = [&] { v.f_Insert([&s] { s.f_Use(); }); }; fA(); fg_KV(v); } // C the container
void x06() { CState s; V v; auto fA = [&] { v.f_Insert([&s] { s.f_Use(); }); }; fA(); fg_KP(&v); } // W  by a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stor{{.*}}
void x07() { CState s; CDV v; auto fA = [&] { v.f_Insert([&s] { s.f_Use(); }); }; fA(); fg_KV(v); } // C  derived given to one of the base
void x08() { CState s; V v; auto fA = [&] { v.f_Insert([&s] { s.f_Use(); }); }; fA(); CVB *q = new CVD; q->f_K(v); } // C  by the base's function, whose override breaks it
void x09() { CState s; V v; auto fA = [&] { v.f_Insert([&s] { s.f_Use(); }); }; fA(); g_lKeep(v); } // C  a closure of the unit that breaks it
void x10() { CState s; PV v; auto fA = [&] { v.f_Add([&s] { s.f_Use(); }); }; fA(); fg_UN(v); } // W a class of the project, not listed: undeclared
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stor{{.*}}
void x11() { CState s; PV v; auto fA = [&] { v.f_Add([&s] { s.f_Use(); }); }; fA(); fg_KN(v); } // W  the same, declared
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stor{{.*}}
void x12() { CState s; V v; auto fA = [&] { v.f_Insert([&s] { s.f_Use(); }); }; fA(); v.f_Clear(); } // C plain
