// A function that MoveFunctions or ForwardFunctions lists is taken by its callers for a cast of its argument, so its body is held to that where it is
// defined: static assertions, names of types, empty statements and one return of its parameter through casts to a reference or a pointer, or through
// another listed function. Of one parameter, a free function. A template is judged as written where nothing depends on its parameters, else by its
// instantiations, and reported once.
// RUN: clang-tidy --checks='-*,malterlib-actor-phase' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', MoveFunctions: '::NMib::fg_Move;::std::move;::NProject::fg_Take;::NProject::fg_TakeAsserted;::NProject::fg_TakePointer;::NProject::fg_TakeNamed;::NProject::fg_TakeFrees;::NProject::fg_TakeDeletes;::NProject::fg_TakeValue;::NProject::fg_TakeReads;::NProject::fg_TakeClears;::NProject::fg_TakeOther;::NProject::fg_TakeConverted;::NProject::fg_TakeTry;::NProject::fg_TakeEmpty;::NProject::fg_TakeTwo;::NProject::fg_TakeChoice;::NProject::fg_TakeDeclared;::NProject::fg_TakeAlias;::NProject::fg_TakeThrough;::NProject::fg_TakeDependent;::NProject::fg_TakeDeduced;::NProject::fg_TakeTrailing;::NProject::fg_TakeConverts;::NProject::fg_TakeCastConverts;::NProject::fg_TakeMakes;::NProject::fg_TakePack;::NProject::fg_TakeItself;::NProject::fg_TakeNever;::NProject::fg_TakeSpecial;::NProject::fg_TakeCopy'}}" %s -- -std=c++23 -Wno-everything -I %S/Inputs 2>&1 | FileCheck %s --implicit-check-not='{{warning|error}}:'
#include "malterlib-actor-phase.h"

struct CItem { int m_V = 0; void f_Clear(); operator int &(); };
void fg_CleanAll();
struct CMade { CMade(CItem &); int m_n; };
template <typename T> struct TCAddReference { using CType = T &&; };
extern int g_nTouched;
extern int *g_pHeap;
extern CItem g_Item;

namespace NProject
{
	template <typename T> T &&fg_Take(T &_Value) { return static_cast<T &&>(_Value); }
	template <typename T> T &&fg_TakeAsserted(T &_Value) { static_assert(sizeof(T) > 0); return (static_cast<T &&>(_Value)); }
	template <typename T> T *fg_TakePointer(T *_pValue) { return _pValue; }
	CItem const &fg_TakeNamed(CItem &_Value) { return const_cast<CItem const &>(_Value); }
	template <typename T> T &&fg_TakeDeclared(T &_Value);
	// Of two parameters it isn't taken for a cast.
	template <typename T> T &&fg_TakeTwo(T &_Value, int _n) { g_nTouched = _n; return static_cast<T &&>(_Value); }

	template <typename T> T &&fg_TakeFrees(T &_Value) { fg_CleanAll(); return static_cast<T &&>(_Value); }
// CHECK: :[[@LINE-1]]:54: warning: 'fg_TakeFrees' is listed as a move or a forward (MoveFunctions, ForwardFunctions), which its callers take for a cast of its argument, but its body does more here; only return the parameter through casts to a reference or a pointer, or take it off the list [malterlib-actor-phase]
	template <typename T> T &&fg_TakeDeletes(T &_Value) { delete g_pHeap; return static_cast<T &&>(_Value); }
// CHECK: :[[@LINE-1]]:56: warning: 'fg_TakeDeletes' is listed as a move or a forward (MoveFunctions, ForwardFunctions), which its callers take for a cast of its argument, but its body does more here; only return the parameter through casts to a reference or a pointer, or take it off the list [malterlib-actor-phase]
	template <typename T> T fg_TakeValue(T &_Value) { return static_cast<T &&>(_Value); }
// CHECK: :[[@LINE-1]]:26: warning: 'fg_TakeValue' is listed as a move or a forward (MoveFunctions, ForwardFunctions), which its callers take for a cast of its argument, but it gives a value where it is instantiated as 'NProject::fg_TakeValue<CItem>'; only return the parameter through casts to a reference or a pointer, or take it off the list [malterlib-actor-phase]
	template <typename T> T &&fg_TakeReads(T &_Value) { g_nTouched = _Value.m_V; return static_cast<T &&>(_Value); }
// CHECK: :[[@LINE-1]]:54: warning: 'fg_TakeReads' is listed as a move or a forward (MoveFunctions, ForwardFunctions), which its callers take for a cast of its argument, but its body does more here where it is instantiated as 'NProject::fg_TakeReads<CItem>'; only return the parameter through casts to a reference or a pointer, or take it off the list [malterlib-actor-phase]
	CItem &&fg_TakeClears(CItem &_Value) { _Value.f_Clear(); return static_cast<CItem &&>(_Value); }
// CHECK: :[[@LINE-1]]:41: warning: 'fg_TakeClears' is listed as a move or a forward (MoveFunctions, ForwardFunctions), which its callers take for a cast of its argument, but its body does more here; only return the parameter through casts to a reference or a pointer, or take it off the list [malterlib-actor-phase]
	CItem &fg_TakeOther(CItem &_Value) { return g_Item; }
// CHECK: :[[@LINE-1]]:39: warning: 'fg_TakeOther' is listed as a move or a forward (MoveFunctions, ForwardFunctions), which its callers take for a cast of its argument, but its body does more here; only return the parameter through casts to a reference or a pointer, or take it off the list [malterlib-actor-phase]
	int &fg_TakeConverted(CItem &_Value) { return _Value; }
// CHECK: :[[@LINE-1]]:41: warning: 'fg_TakeConverted' is listed as a move or a forward (MoveFunctions, ForwardFunctions), which its callers take for a cast of its argument, but its body does more here; only return the parameter through casts to a reference or a pointer, or take it off the list [malterlib-actor-phase]
	CItem &fg_TakeTry(CItem &_Value) try { return _Value; } catch (...) { fg_CleanAll(); return _Value; }
// CHECK: :[[@LINE-1]]:35: warning: 'fg_TakeTry' is listed as a move or a forward (MoveFunctions, ForwardFunctions), which its callers take for a cast of its argument, but its body does more here; only return the parameter through casts to a reference or a pointer, or take it off the list [malterlib-actor-phase]
	CItem &fg_TakeEmpty(CItem &_Value) { }
// CHECK: :[[@LINE-1]]:37: warning: 'fg_TakeEmpty' is listed as a move or a forward (MoveFunctions, ForwardFunctions), which its callers take for a cast of its argument, but its body does more here; only return the parameter through casts to a reference or a pointer, or take it off the list [malterlib-actor-phase]
	CItem &&fg_TakeCopy(CItem _Value) { return static_cast<CItem &&>(_Value); }
// CHECK: :[[@LINE-1]]:38: warning: 'fg_TakeCopy' is listed as a move or a forward (MoveFunctions, ForwardFunctions), which its callers take for a cast of its argument, but its body does more here; only return the parameter through casts to a reference or a pointer, or take it off the list [malterlib-actor-phase]
	CItem &fg_TakeChoice(CItem &_Value) { return g_nTouched ? _Value : g_Item; }
// CHECK: :[[@LINE-1]]:40: warning: 'fg_TakeChoice' is listed as a move or a forward (MoveFunctions, ForwardFunctions), which its callers take for a cast of its argument, but its body does more here; only return the parameter through casts to a reference or a pointer, or take it off the list [malterlib-actor-phase]

	template <typename T> T &&fg_TakeAlias(T &_Value) { using CType = T; typedef T CSame; ; return static_cast<CType &&>(_Value); }
	template <typename T> T &&fg_TakeThrough(T &_Value) { return fg_Take(_Value); }
	template <typename T> typename TCAddReference<T>::CType fg_TakeDependent(T &_Value) { return static_cast<T &&>(_Value); }
	template <typename T> decltype(auto) fg_TakeDeduced(T &_Value) { return static_cast<T &&>(_Value); }
	template <typename T> auto fg_TakeTrailing(T &_Value) -> decltype(static_cast<T &&>(_Value)) { return static_cast<T &&>(_Value); }

	// Only what it is instantiated with makes it do more.
	template <typename T> int &fg_TakeConverts(T &_Value) { return _Value; }
// CHECK: :[[@LINE-1]]:58: warning: 'fg_TakeConverts' is listed as a move or a forward (MoveFunctions, ForwardFunctions), which its callers take for a cast of its argument, but its body does more here where it is instantiated as 'NProject::fg_TakeConverts<CItem>'; only return the parameter through casts to a reference or a pointer, or take it off the list [malterlib-actor-phase]
	template <typename T> int &fg_TakeCastConverts(T &_Value) { return static_cast<int &>(_Value); }
// CHECK: :[[@LINE-1]]:62: warning: 'fg_TakeCastConverts' is listed as a move or a forward (MoveFunctions, ForwardFunctions), which its callers take for a cast of its argument, but its body does more here where it is instantiated as 'NProject::fg_TakeCastConverts<CItem>'; only return the parameter through casts to a reference or a pointer, or take it off the list [malterlib-actor-phase]
	template <typename T> CMade const &fg_TakeMakes(T &_Value) { return static_cast<CMade const &>(_Value); }
// CHECK: :[[@LINE-1]]:63: warning: 'fg_TakeMakes' is listed as a move or a forward (MoveFunctions, ForwardFunctions), which its callers take for a cast of its argument, but its body does more here where it is instantiated as 'NProject::fg_TakeMakes<CItem>'; only return the parameter through casts to a reference or a pointer, or take it off the list [malterlib-actor-phase]
	template <typename T, typename ...tp_CParams> T &&fg_TakePack(T &_Value, tp_CParams &&...) { fg_CleanAll(); return static_cast<T &&>(_Value); }
// CHECK: :[[@LINE-1]]:95: warning: 'fg_TakePack' is listed as a move or a forward (MoveFunctions, ForwardFunctions), which its callers take for a cast of its argument, but its body does more here where it is instantiated as 'NProject::fg_TakePack<CItem>'; only return the parameter through casts to a reference or a pointer, or take it off the list [malterlib-actor-phase]
	template <typename T> T &&fg_TakeItself(T &_Value) { return fg_TakeItself(_Value); }
// CHECK: :[[@LINE-1]]:55: warning: 'fg_TakeItself' is listed as a move or a forward (MoveFunctions, ForwardFunctions), which its callers take for a cast of its argument, but its body does more here where it is instantiated as 'NProject::fg_TakeItself<CItem>'; only return the parameter through casts to a reference or a pointer, or take it off the list [malterlib-actor-phase]
	// Not instantiated, what depends on the parameter isn't told.
	template <typename T> T &&fg_TakeNever(T &_Value) { _Value.f_Clear(); return static_cast<T &&>(_Value); }
	template <typename T> T &&fg_TakeSpecial(T &_Value) { return static_cast<T &&>(_Value); }
	template <> int &&fg_TakeSpecial<int>(int &_Value) { ++_Value; return static_cast<int &&>(_Value); }
// CHECK: :[[@LINE-1]]:55: warning: 'fg_TakeSpecial<int>' is listed as a move or a forward (MoveFunctions, ForwardFunctions), which its callers take for a cast of its argument, but its body does more here; only return the parameter through casts to a reference or a pointer, or take it off the list [malterlib-actor-phase]
}
struct COther : CItem { };
template <typename T>
void fg_UseAll(T &_Item)
{
	using namespace NProject;
	fg_Take(_Item); fg_TakeAsserted(_Item); fg_TakePointer(&_Item); fg_TakeFrees(_Item); fg_TakeDeletes(_Item); fg_TakeValue(_Item); fg_TakeReads(_Item); fg_TakeTwo(_Item, 1);
	fg_TakeAlias(_Item); fg_TakeThrough(_Item); fg_TakeDependent(_Item); fg_TakeDeduced(_Item); fg_TakeTrailing(_Item);
	fg_TakeConverts(_Item); fg_TakeCastConverts(_Item); fg_TakeMakes(_Item); fg_TakePack(_Item); fg_TakePack(_Item, 1); fg_TakeItself(_Item); fg_TakeSpecial(_Item);
}
void fg_Use(CItem &_Item, COther &_Other, int &_n) { fg_UseAll(_Item); fg_UseAll(_Other); NProject::fg_TakeConverts(_n); NProject::fg_TakeSpecial(_n); }
