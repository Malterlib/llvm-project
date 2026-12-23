// RUN: %check_clang_tidy -std=c++20-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', KeptConstParameters: true}}" -- -I %S/Inputs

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
void a01() { CState s; V v; v.f_Insert([&s] { s.f_Use(); }); for (auto &f : v) f(); } // C the loop over a vector (reported as on the pushed head until 7.2.1g: R248)
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a02() { CState s; LL v; v.f_Insert([&s] { s.f_Use(); }); for (auto &f : v) f(); } // C over a linked list (reported as on the pushed head until 7.2.1g: R248)
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a03() { CState s; V v; for (auto &f : v) f = [&] { s.f_Use(); }; for (auto &f : v) f(); } // C assigned in one (reported as on the pushed head until 7.2.1g: R248)
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
TCFuture<int> a04() { CState s; V v; v.f_Insert([&s] { s.f_Use(); }); for (auto &f : v) f(); co_return 0; } // C in a coroutine (reported as on the pushed head until 7.2.1g: R248)
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a05() { CState s; V v; auto fAdd = [&] { v.f_Insert([&s] { s.f_Use(); }); }; fAdd(); for (auto &f : v) f(); } // C added by a closure
void a06() { CState s; V v; v.f_Insert([&s] { s.f_Use(); }); fg_Declared(v); } // C given to a function declared so (reported as on the pushed head until 7.2.1g: R248)
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
TCFuture<int> a07() { CState s; V v; v.f_Insert([&s] { s.f_Use(); }); co_await fg_Each(v, [&](auto &&_f) -> TCFuture<int> { _f(); co_return 0; }); co_return 0; } // C to a coroutine, with what it runs for each (reported as on the pushed head until 7.2.1g: R248)
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void b01() { V v; CState s; v.f_Insert([&s] { s.f_Use(); }); for (auto &f : v) f(); } // W the vector first
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void b02() { LL v; CState s; v.f_Insert([&s] { s.f_Use(); }); for (auto &f : v) f(); } // W the linked list first
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
V b03() { CState s; V v; v.f_Insert([&s] { s.f_Use(); }); for (auto &f : v) f(); return v; } // W returned
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void b04(RF &_o) { CState s; V v; v.f_Insert([&s] { s.f_Use(); }); for (auto &f : v) _o = f; } // W copied out in the loop
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:91: warning: 's' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void b05(RF &_o) { CState s; LL v; v.f_Insert([&s] { s.f_Use(); }); for (auto &f : v) _o = static_cast<RF &&>(f); } // W moved out in the loop
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:92: warning: 's' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void b06() { CState s; static V v; for (auto &f : v) f = [&] { s.f_Use(); }; } // W static
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 's' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:59: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void b07(V &_o) { CState s; for (auto &f : _o) f = [&] { s.f_Use(); }; } // W the caller's
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 's' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:53: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void b08() { CState s; V v; v.f_Insert([&s] { s.f_Use(); }); fg_Undeclared(v); } // W a function that declares nothing
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void b09(V &_o) { CState s; V v; v.f_Insert([&s] { s.f_Use(); }); fg_Beside(v, _o); } // W given another list beside it
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void b10() { CState s; V v; v.f_Insert([&s] { s.f_Use(); }); fg_Beside(v, g_v); } // W a global one
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a08() { CState s; V v; v.f_Insert([&s] { s.f_Use(); }); V const &c = v; for (auto &f : c) f(); } // C the loop over it as const (reported as on the pushed head until 7.2.1g: R248)
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void b11(RF &_o) { CState s; V v; v.f_Insert([&s] { s.f_Use(); }); V const &c = v; for (auto &f : c) _o = f; } // W copied out of it as const
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:107: warning: 's' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// The word is read on a reference only: by value or by a pointer the declared one is judged as the one that declares nothing.
void fg_ByValue(DMibKeepsEntries V _c); void fg_ByValueUndeclared(V _c); void fg_ByPointer(DMibKeepsEntries V *_pC); void fg_ByPointerUndeclared(V *_pC);
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: '_c' is declared to keep the entries of the container it is given (DMibKeepsEntries), but 'V' (aka 'NReal::NContainer::TCVector<NReal::NFunc{{.*}}
void c01() { CState s; V v; v.f_Insert([&s] { s.f_Use(); }); fg_ByValue(v); } // pinned, right but reported: by value, declared
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void c02() { CState s; V v; v.f_Insert([&s] { s.f_Use(); }); fg_ByValueUndeclared(v); } // pinned, right but reported: by value, not declared
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void c03() { CState s; V v; v.f_Insert([&s] { s.f_Use(); }); fg_ByPointer(&v); } // pinned, reported: by a pointer, declared
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void c04() { CState s; V v; v.f_Insert([&s] { s.f_Use(); }); fg_ByPointerUndeclared(&v); } // pinned, reported: by a pointer, not declared
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// The declarations of these are wrong, which is reported in their bodies (R256's body check). Their calls go by the word.
void fg_Clears(DMibKeepsEntries V &_c) { _c.f_Clear(); } // W wrong declaration: removes
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: '_c' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Clear' here (names rule N1a) [ma{{.*}}
void fg_Adds(DMibKeepsEntries V &_c) { _c.f_Insert(); } // W wrong declaration: adds
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: '_c' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Insert' here (names rule N1a) [m{{.*}}
void fg_Moves(DMibKeepsEntries V &_c) { g_v = static_cast<V &&>(_c); } // W wrong declaration: moves all of them out
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: '_c' is declared to keep its entries where they are (DMibKeepsEntries), but it is moved from here (names rule N1e) [malterlib-actor-phase]{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:65: warning: '_c' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void d01() { CState s; V v; v.f_Insert([&s] { s.f_Use(); }); fg_Clears(v); } // pinned, silent: given to the one that removes (reported as on the pushed head until 7.2.1g: R248)
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void d02() { CState s; V v; v.f_Insert([&s] { s.f_Use(); }); fg_Adds(v); } // pinned, silent: to the one that adds (reported as on the pushed head until 7.2.1g: R248)
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void d03() { CState s; V v; v.f_Insert([&s] { s.f_Use(); }); fg_Moves(v); } // pinned, a DEFECT that is silent: to the one that moves them out (reported as on the pushed head until 7.2.1g: R248)
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
