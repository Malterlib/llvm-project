// Listed casts and their callers: the callers are told by the list, in sight or only declared, and a listed body that does more, also only where it is
// instantiated, is reported where it is defined, once.
// RUN: clang-tidy --checks='-*,malterlib-actor-phase,malterlib-coroutine-actor-reference,malterlib-actor-dispatch-this' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', MoveFunctions: '::NProject::CS::fs_Take;::NProject::fg_Take;::NProject::fg_Take2;::NProject::fg_TakeClears;::NProject::fg_TakeDeletes;::NProject::fg_TakeFrees;::NProject::fg_TakeReads;::NProject::fg_TakeValue;::NProject::fg_TakeWrites'}}" %s -- -std=c++23 -Wno-everything -I %S/Inputs 2>&1 | FileCheck %s --check-prefixes=CHECK,DECL --allow-unused-prefixes --implicit-check-not='{{warning|error}}:'
// RUN: clang-tidy --checks='-*,malterlib-actor-phase,malterlib-coroutine-actor-reference,malterlib-actor-dispatch-this' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', MoveFunctions: '::NProject::CS::fs_Take;::NProject::fg_Take;::NProject::fg_Take2;::NProject::fg_TakeClears;::NProject::fg_TakeDeletes;::NProject::fg_TakeFrees;::NProject::fg_TakeReads;::NProject::fg_TakeValue;::NProject::fg_TakeWrites'}}" %s -- -std=c++23 -Wno-everything -DSEEN -I %S/Inputs 2>&1 | FileCheck %s --check-prefixes=CHECK,SEEN --allow-unused-prefixes --implicit-check-not='{{warning|error}}:'
// Piece 2: listed casts. NProject::* are listed in MoveFunctions / ForwardFunctions by the run's options.
#include "malterlib-async-destroy.h"
#include "malterlib-actor-phase.h"
#ifdef SEEN
#define BODY(...) { __VA_ARGS__ }
#else
#define BODY(...) ;
#endif
struct CEntry { TCSharedPointer<bool> m_pDestroyed; TCFunction<void ()> m_f; int m_V = 0; ~CEntry(); };
struct CSubs; struct CApp; extern CSubs *g_pSubs; extern int g_nTouched; extern int *g_pHeap; void fg_CleanAll();
int fg_ReadApp(CApp &_App); void fg_WriteApp(CApp &_App);
namespace NProject
{
	template <typename T> T &&fg_Take(T &_Value) BODY(return static_cast<T &&>(_Value);)
	template <typename T> T &&fg_TakeFrees(T &_Value) BODY(fg_CleanAll(); return static_cast<T &&>(_Value);)
// SEEN: :[[@LINE-1]]:57: warning: 'fg_TakeFrees' is listed as a move or a forward (MoveFunctions, ForwardFunctions), which its callers take for a cast of its argument, but its body does more here; only return the parameter through casts to a reference or a pointer, or take it off the list [malterlib-actor-phase]
	template <typename T> T &&fg_TakeDeletes(T &_Value) BODY(delete g_pHeap; g_pHeap = nullptr; return static_cast<T &&>(_Value);)
// SEEN: :[[@LINE-1]]:59: warning: 'fg_TakeDeletes' is listed as a move or a forward (MoveFunctions, ForwardFunctions), which its callers take for a cast of its argument, but its body does more here; only return the parameter through casts to a reference or a pointer, or take it off the list [malterlib-actor-phase]
	template <typename T> T fg_TakeValue(T &_Value) BODY(T New = static_cast<T &&>(_Value); fg_CleanAll(); return New;)
// SEEN: :[[@LINE-1]]:26: warning: 'fg_TakeValue' is listed as a move or a forward (MoveFunctions, ForwardFunctions), which its callers take for a cast of its argument, but it gives a value where it is instantiated as 'NProject::fg_TakeValue<NMib::NFunction::TCFunction<void ()>>'; only return the parameter through casts to a reference or a pointer, or take it off the list [malterlib-actor-phase]
	template <typename T> T &&fg_TakeReads(T &_Value) BODY(g_nTouched = fg_ReadApp(_Value); return static_cast<T &&>(_Value);)
// SEEN: :[[@LINE-1]]:57: warning: 'fg_TakeReads' is listed as a move or a forward (MoveFunctions, ForwardFunctions), which its callers take for a cast of its argument, but its body does more here where it is instantiated as 'NProject::fg_TakeReads<CApp>'; only return the parameter through casts to a reference or a pointer, or take it off the list [malterlib-actor-phase]
	template <typename T> T &&fg_TakeWrites(T &_Value) BODY(fg_WriteApp(_Value); return static_cast<T &&>(_Value);)
// SEEN: :[[@LINE-1]]:58: warning: 'fg_TakeWrites' is listed as a move or a forward (MoveFunctions, ForwardFunctions), which its callers take for a cast of its argument, but its body does more here where it is instantiated as 'NProject::fg_TakeWrites<CApp>'; only return the parameter through casts to a reference or a pointer, or take it off the list [malterlib-actor-phase]
	template <typename T> T &&fg_TakeClears(T &_Value) BODY(_Value.f_Clear(); return static_cast<T &&>(_Value);)
// SEEN: :[[@LINE-1]]:58: warning: 'fg_TakeClears' is listed as a move or a forward (MoveFunctions, ForwardFunctions), which its callers take for a cast of its argument, but its body does more here where it is instantiated as 'NProject::fg_TakeClears<NMib::NContainer::TCMap<int, CEntry>>'; only return the parameter through casts to a reference or a pointer, or take it off the list [malterlib-actor-phase]
	template <typename T> T &&fg_Take2(T &_Value, int _n) BODY(return static_cast<T &&>(_Value);)
	struct CS { template <typename T> static T &&fs_Take(T &_Value) BODY(return static_cast<T &&>(_Value);) template <typename T> T &&f_Take(T &_Value) BODY(return static_cast<T &&>(_Value);) };
	template <typename T> T &&fg_NotListed(T &_Value) BODY(return static_cast<T &&>(_Value);)
}
struct CSubs : CActor
{
	TCMap<int, CEntry> mp_Entries;
	auto d1_r() { CEntry *pEntry = &mp_Entries[1]; return g_ActorSubscription / [this, pEntry, pDestroyed = pEntry->m_pDestroyed]() -> TCFuture<int> { if (*pDestroyed) co_return 0; auto f = NProject::fg_Take(pEntry->m_f); mp_Entries.f_Remove(pEntry); co_return 1; }; }
	auto d2_w() { CEntry *pEntry = &mp_Entries[1]; return g_ActorSubscription / [this, pEntry, pDestroyed = pEntry->m_pDestroyed]() -> TCFuture<int> { if (*pDestroyed) co_return 0; auto f = NProject::fg_TakeFrees(pEntry->m_f); mp_Entries.f_Remove(pEntry); co_return 1; }; }
	auto d3_w() { CEntry *pEntry = &mp_Entries[1]; return g_ActorSubscription / [this, pEntry, pDestroyed = pEntry->m_pDestroyed]() -> TCFuture<int> { if (*pDestroyed) co_return 0; auto f = NProject::fg_TakeDeletes(pEntry->m_f); mp_Entries.f_Remove(pEntry); co_return 1; }; }
	auto d4_w() { CEntry *pEntry = &mp_Entries[1]; return g_ActorSubscription / [this, pEntry, pDestroyed = pEntry->m_pDestroyed]() -> TCFuture<int> { if (*pDestroyed) co_return 0; auto f = NProject::fg_TakeValue(pEntry->m_f); mp_Entries.f_Remove(pEntry); co_return 1; }; }
// CHECK: :[[@LINE-1]]:245: warning: 'pEntry' refers into the data of the actor and is used after a suspension, during which other calls of the actor can change or erase the data; look it up again, or re-validate it with fg_OnResume [malterlib-coroutine-actor-reference]
	auto d5_w() { CEntry *pEntry = &mp_Entries[1]; return g_ActorSubscription / [this, pEntry, pDestroyed = pEntry->m_pDestroyed]() -> TCFuture<int> { if (*pDestroyed) co_return 0; (void)NProject::fg_TakeClears(mp_Entries); mp_Entries.f_Remove(pEntry); co_return 1; }; }
	auto d6_x() { CEntry *pEntry = &mp_Entries[1]; return g_ActorSubscription / [this, pEntry, pDestroyed = pEntry->m_pDestroyed]() -> TCFuture<int> { if (*pDestroyed) co_return 0; auto f = NProject::fg_Take2(pEntry->m_f, 1); mp_Entries.f_Remove(pEntry); co_return 1; }; }
// DECL: :[[@LINE-1]]:244: warning: 'pEntry' refers into the data of the actor and is used after a suspension, during which other calls of the actor can change or erase the data; look it up again, or re-validate it with fg_OnResume [malterlib-coroutine-actor-reference]
	auto d7_x() { CEntry *pEntry = &mp_Entries[1]; return g_ActorSubscription / [this, pEntry, pDestroyed = pEntry->m_pDestroyed]() -> TCFuture<int> { if (*pDestroyed) co_return 0; auto f = NProject::CS::fs_Take(pEntry->m_f); mp_Entries.f_Remove(pEntry); co_return 1; }; }
// DECL: :[[@LINE-1]]:244: warning: 'pEntry' refers into the data of the actor and is used after a suspension, during which other calls of the actor can change or erase the data; look it up again, or re-validate it with fg_OnResume [malterlib-coroutine-actor-reference]
	auto d8_x() { CEntry *pEntry = &mp_Entries[1]; return g_ActorSubscription / [this, pEntry, pDestroyed = pEntry->m_pDestroyed]() -> TCFuture<int> { if (*pDestroyed) co_return 0; auto f = NProject::fg_NotListed(pEntry->m_f); mp_Entries.f_Remove(pEntry); co_return 1; }; }
// DECL: :[[@LINE-1]]:245: warning: 'pEntry' refers into the data of the actor and is used after a suspension, during which other calls of the actor can change or erase the data; look it up again, or re-validate it with fg_OnResume [malterlib-coroutine-actor-reference]
	auto d9_w() { CEntry *pEntry = &mp_Entries[1]; return g_ActorSubscription / [this, pEntry, pDestroyed = pEntry->m_pDestroyed]() -> TCFuture<int> { if (*pDestroyed) co_return 0; (void)NProject::fg_Take((f_Clean(), pEntry->m_f)); mp_Entries.f_Remove(pEntry); co_return 1; }; }
// CHECK: :[[@LINE-1]]:215: warning: 'pEntry' refers into the data of the actor and is used after a suspension, during which other calls of the actor can change or erase the data; look it up again, or re-validate it with fg_OnResume [malterlib-coroutine-actor-reference]
	auto d10_r() { CEntry *pEntry = &mp_Entries[1]; return g_ActorSubscription / [this, pEntry, pDestroyed = pEntry->m_pDestroyed]() -> TCFuture<int> { if (*pDestroyed) co_return 0; auto f = fg_Move(pEntry->m_f); mp_Entries.f_Remove(pEntry); co_return 1; }; }
	void f_Clean();
};
struct CApp : CActor { int mp_n = 0; void f_Clear(); };
struct COther : CActor
{
	CApp *mp_pApp = nullptr;
	void e1_r() { CApp &App = *mp_pApp; auto &&Same = NProject::fg_Take(App); }
	void e2_w() { CApp &App = *mp_pApp; auto &&Same = NProject::fg_TakeReads(App); }
	void e3_w() { CApp &App = *mp_pApp; auto &&Same = NProject::fg_TakeWrites(App); }
	void e4_w() { CApp &App = *mp_pApp; auto &&Same = NProject::fg_TakeClears(App); }
	void e5_x() { CApp &App = *mp_pApp; auto &&Same = NProject::fg_Take2(App, 1); }
// DECL: :[[@LINE-1]]:71: warning: 'fg_Take2' is given the object of an actor, which it uses like 'this' on the actor the call runs on, but this may be of another actor; give it the object of the current actor, like 'this', or call it on the actor of the object [malterlib-actor-dispatch-this]
	void e6_x() { CApp &App = *mp_pApp; auto &&Same = NProject::CS::fs_Take(App); }
// DECL: :[[@LINE-1]]:74: warning: 'fs_Take' is given the object of an actor, which it uses like 'this' on the actor the call runs on, but this may be of another actor; give it the object of the current actor, like 'this', or call it on the actor of the object [malterlib-actor-dispatch-this]
	void e7_x() { CApp &App = *mp_pApp; auto &&Same = NProject::fg_NotListed(App); }
// DECL: :[[@LINE-1]]:75: warning: 'fg_NotListed' is given the object of an actor, which it uses like 'this' on the actor the call runs on, but this may be of another actor; give it the object of the current actor, like 'this', or call it on the actor of the object [malterlib-actor-dispatch-this]
	void e8_w() { CApp &App = *mp_pApp; auto &&Same = NProject::fg_Take(App); fg_WriteApp(Same); }
// CHECK: :[[@LINE-1]]:88: warning: 'fg_WriteApp' is given the object of an actor, which it uses like 'this' on the actor the call runs on, but this may be of another actor; give it the object of the current actor, like 'this', or call it on the actor of the object [malterlib-actor-dispatch-this]
	void e9_w() { fg_WriteApp(*mp_pApp); }
// CHECK: :[[@LINE-1]]:28: warning: 'fg_WriteApp' is given the object of an actor, which it uses like 'this' on the actor the call runs on, but this may be of another actor; give it the object of the current actor, like 'this', or call it on the actor of the object [malterlib-actor-dispatch-this]
};
