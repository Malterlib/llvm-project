// A function that the MoveFunctions option lists is a cast, the same whether its body is in sight or only declared: it ends nothing between the test of
// a flag and the use of the entry, and doesn't use the object it is given. One that only declares DMibForwardsArgument can do more than give it.
// RUN: clang-tidy --checks='-*,malterlib-coroutine-actor-reference,malterlib-actor-dispatch-this' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', MoveFunctions: '::NMib::fg_Move;::std::move;::NProject::fg_Take'}}" %s -- -std=c++23 -Wno-everything -I %S/Inputs 2>&1 | FileCheck %s --implicit-check-not='{{warning|error}}:'
// RUN: clang-tidy --checks='-*,malterlib-coroutine-actor-reference,malterlib-actor-dispatch-this' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', MoveFunctions: '::NMib::fg_Move;::std::move;::NProject::fg_Take'}}" %s -- -std=c++23 -Wno-everything -DSEEN -I %S/Inputs 2>&1 | FileCheck %s --implicit-check-not='{{warning|error}}:'
#include "malterlib-async-destroy.h"
#include "malterlib-actor-phase.h"
#ifdef SEEN
#define BODY(...) { __VA_ARGS__ }
#else
#define BODY(...) ;
#endif

namespace NProject { template <typename T> T &&fg_Take(T &_Value) BODY(return static_cast<T &&>(_Value);) }
int g_nTouched;
template <typename T> T &fg_Touch(DMibForwardsArgument T &_Value) BODY(delete new int; return _Value;)

struct CEntry { TCSharedPointer<bool> m_pDestroyed; TCFunction<void ()> m_f; int m_V = 0; };
struct CSubs : CActor
{
	TCMap<int, CEntry> mp_Entries;
	void f_Clean() BODY(mp_Entries.f_Clear();)
	auto f_Right1() { CEntry *pEntry = &mp_Entries[1]; return g_ActorSubscription / [this, pEntry, pDestroyed = pEntry->m_pDestroyed]() -> TCFuture<int> { if (*pDestroyed) co_return 0; auto f = NProject::fg_Take(pEntry->m_f); mp_Entries.f_Remove(pEntry); co_return 1; }; }
	auto f_Wrong1() { CEntry *pEntry = &mp_Entries[1]; return g_ActorSubscription / [this, pEntry, pDestroyed = pEntry->m_pDestroyed]() -> TCFuture<int> { if (*pDestroyed) co_return 0; f_Clean(); mp_Entries.f_Remove(pEntry); co_return 1; }; }
// CHECK: :[[@LINE-1]]:214: warning: 'pEntry' refers into the data of the actor and is used after a suspension, during which other calls of the actor can change or erase the data; look it up again, or re-validate it with fg_OnResume [malterlib-coroutine-actor-reference]
	auto f_Wrong2() { CEntry *pEntry = &mp_Entries[1]; return g_ActorSubscription / [this, pEntry, pDestroyed = pEntry->m_pDestroyed]() -> TCFuture<int> { if (*pDestroyed) co_return 0; fg_Touch(mp_Entries); mp_Entries.f_Remove(pEntry); co_return 1; }; }
// CHECK: :[[@LINE-1]]:225: warning: 'pEntry' refers into the data of the actor and is used after a suspension, during which other calls of the actor can change or erase the data; look it up again, or re-validate it with fg_OnResume [malterlib-coroutine-actor-reference]
};

struct CApp;
CApp *fg_Read(DMibForwardsArgument CApp *_pApp);
struct CApp : CActor { int mp_n = 0; };
CApp *fg_Read(DMibForwardsArgument CApp *_pApp) BODY(g_nTouched = _pApp->mp_n; return _pApp;)
void fg_Given(CApp *_pApp);
struct COther : CActor
{
	CApp *mp_pApp = nullptr;
	void f_Right2() { CApp &App = *mp_pApp; auto &&Same = NProject::fg_Take(App); }
	void f_Wrong3() { fg_Read(mp_pApp); }
// CHECK: :[[@LINE-1]]:28: warning: 'fg_Read' is given the object of an actor, which it uses like 'this' on the actor the call runs on, but this may be of another actor; give it the object of the current actor, like 'this', or call it on the actor of the object [malterlib-actor-dispatch-this]
};
