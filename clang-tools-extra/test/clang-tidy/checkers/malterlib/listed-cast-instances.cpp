// Listed casts and their callers: the callers are told by the list, in sight or only declared, and a listed body that does more, also only where it is
// instantiated, is reported where it is defined, once.
// RUN: clang-tidy --checks='-*,malterlib-actor-phase,malterlib-coroutine-actor-reference,malterlib-actor-dispatch-this' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', MoveFunctions: '::NProject::h1;::NProject::h10;::NProject::h11;::NProject::h12;::NProject::h15;::NProject::h16;::NProject::h24;::NProject::h25;::NProject::h4'}}" %s -- -std=c++23 -Wno-everything -I %S/Inputs 2>&1 | FileCheck %s --check-prefixes=CHECK,DECL --allow-unused-prefixes --implicit-check-not='{{warning|error}}:'
// RUN: clang-tidy --checks='-*,malterlib-actor-phase,malterlib-coroutine-actor-reference,malterlib-actor-dispatch-this' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', MoveFunctions: '::NProject::h1;::NProject::h10;::NProject::h11;::NProject::h12;::NProject::h15;::NProject::h16;::NProject::h24;::NProject::h25;::NProject::h4'}}" %s -- -std=c++23 -Wno-everything -DSEEN -I %S/Inputs 2>&1 | FileCheck %s --check-prefixes=CHECK,SEEN --allow-unused-prefixes --implicit-check-not='{{warning|error}}:'
// Callers of listed functions (h*) whose body does more only where it is instantiated, or with an empty pack. h10 to h53 are all listed.
#include "malterlib-async-destroy.h"
#include "malterlib-actor-phase.h"
#ifdef SEEN
#define BODY(...) { __VA_ARGS__ }
#else
#define BODY(...) ;
#endif
void fg_CleanAll(); extern int g_n; struct CApp; void fg_WriteApp(CApp &_App);
struct CConv { int m_V = 0; operator int &() { fg_CleanAll(); return m_V; } operator CConv *() { fg_CleanAll(); return nullptr; } };
struct CMade { CMade(CConv &) { fg_CleanAll(); } CMade(CApp &_App) { fg_WriteApp(_App); } int m_n; };
// CHECK: :[[@LINE-1]]:82: warning: 'fg_WriteApp' is given the object of an actor, which it uses like 'this' on the actor the call runs on, but this may be of another actor; give it the object of the current actor, like 'this', or call it on the actor of the object [malterlib-actor-dispatch-this]
struct CEntry { TCSharedPointer<bool> m_pDestroyed; CConv m_C; int m_V = 0; ~CEntry(); }; CEntry &fg_CleanGet(); CApp &fg_OtherApp();
namespace NProject
{
	template <typename T> int &h10(T &_V) BODY(return _V;)
// SEEN: :[[@LINE-1]]:45: warning: 'h10' is listed as a move or a forward (MoveFunctions, ForwardFunctions), which its callers take for a cast of its argument, but its body does more here where it is instantiated as 'NProject::h10<CConv>'; only return the parameter through casts to a reference or a pointer, or take it off the list [malterlib-actor-phase]
	template <typename T> int &h11(T &_V) BODY(return static_cast<int &>(_V);)
// SEEN: :[[@LINE-1]]:45: warning: 'h11' is listed as a move or a forward (MoveFunctions, ForwardFunctions), which its callers take for a cast of its argument, but its body does more here where it is instantiated as 'NProject::h11<CConv>'; only return the parameter through casts to a reference or a pointer, or take it off the list [malterlib-actor-phase]
	template <typename T> T *h12(T &_V) BODY(return _V;)
// SEEN: :[[@LINE-1]]:43: warning: 'h12' is listed as a move or a forward (MoveFunctions, ForwardFunctions), which its callers take for a cast of its argument, but its body does more here where it is instantiated as 'NProject::h12<CConv>'; only return the parameter through casts to a reference or a pointer, or take it off the list [malterlib-actor-phase]
	template <typename T> CMade const &h15(T &_V) BODY(return static_cast<CMade const &>(_V);)
// SEEN: :[[@LINE-1]]:53: warning: 'h15' is listed as a move or a forward (MoveFunctions, ForwardFunctions), which its callers take for a cast of its argument, but its body does more here where it is instantiated as 'NProject::h15<CConv>'; only return the parameter through casts to a reference or a pointer, or take it off the list [malterlib-actor-phase]
	template <typename T> CMade const &h16(T &_V) BODY(return _V;)
// SEEN: :[[@LINE-1]]:53: warning: 'h16' is listed as a move or a forward (MoveFunctions, ForwardFunctions), which its callers take for a cast of its argument, but its body does more here where it is instantiated as 'NProject::h16<CConv>'; only return the parameter through casts to a reference or a pointer, or take it off the list [malterlib-actor-phase]
	template <typename T, typename ...tp> T &&h24(T &_V, tp &&...) BODY(fg_CleanAll(); return static_cast<T &&>(_V);)
// SEEN: :[[@LINE-1]]:70: warning: 'h24' is listed as a move or a forward (MoveFunctions, ForwardFunctions), which its callers take for a cast of its argument, but its body does more here where it is instantiated as 'NProject::h24<CConv>'; only return the parameter through casts to a reference or a pointer, or take it off the list [malterlib-actor-phase]
	template <typename T, typename ...tp> T &&h25(T &_V, tp &&...) BODY(fg_WriteApp(_V); return static_cast<T &&>(_V);)
// SEEN: :[[@LINE-1]]:70: warning: 'h25' is listed as a move or a forward (MoveFunctions, ForwardFunctions), which its callers take for a cast of its argument, but its body does more here where it is instantiated as 'NProject::h25<CApp>'; only return the parameter through casts to a reference or a pointer, or take it off the list [malterlib-actor-phase]
	inline CEntry &h4(CEntry &_V = fg_CleanGet()) BODY(return _V;)
	template <typename T> T &&h1(T &_V) BODY(return static_cast<T &&>(_V);)
}
struct CSubs : CActor
{
	TCMap<int, CEntry> mp_Entries;
	auto rh10_w() { CEntry *pEntry = &mp_Entries[1]; return g_ActorSubscription / [this, pEntry, pDestroyed = pEntry->m_pDestroyed]() -> TCFuture<int> { if (*pDestroyed) co_return 0; (void)NProject::h10(pEntry->m_C); mp_Entries.f_Remove(pEntry); co_return 1; }; }
	auto rh11_w() { CEntry *pEntry = &mp_Entries[1]; return g_ActorSubscription / [this, pEntry, pDestroyed = pEntry->m_pDestroyed]() -> TCFuture<int> { if (*pDestroyed) co_return 0; (void)NProject::h11(pEntry->m_C); mp_Entries.f_Remove(pEntry); co_return 1; }; }
	auto rh12_w() { CEntry *pEntry = &mp_Entries[1]; return g_ActorSubscription / [this, pEntry, pDestroyed = pEntry->m_pDestroyed]() -> TCFuture<int> { if (*pDestroyed) co_return 0; (void)NProject::h12(pEntry->m_C); mp_Entries.f_Remove(pEntry); co_return 1; }; }
	auto rh15_w() { CEntry *pEntry = &mp_Entries[1]; return g_ActorSubscription / [this, pEntry, pDestroyed = pEntry->m_pDestroyed]() -> TCFuture<int> { if (*pDestroyed) co_return 0; (void)NProject::h15(pEntry->m_C); mp_Entries.f_Remove(pEntry); co_return 1; }; }
	auto rh16_w() { CEntry *pEntry = &mp_Entries[1]; return g_ActorSubscription / [this, pEntry, pDestroyed = pEntry->m_pDestroyed]() -> TCFuture<int> { if (*pDestroyed) co_return 0; (void)NProject::h16(pEntry->m_C); mp_Entries.f_Remove(pEntry); co_return 1; }; }
	auto rh24_w() { CEntry *pEntry = &mp_Entries[1]; return g_ActorSubscription / [this, pEntry, pDestroyed = pEntry->m_pDestroyed]() -> TCFuture<int> { if (*pDestroyed) co_return 0; (void)NProject::h24(pEntry->m_C); mp_Entries.f_Remove(pEntry); co_return 1; }; }
	auto rh1_r() { CEntry *pEntry = &mp_Entries[1]; return g_ActorSubscription / [this, pEntry, pDestroyed = pEntry->m_pDestroyed]() -> TCFuture<int> { if (*pDestroyed) co_return 0; (void)NProject::h1(pEntry->m_C); mp_Entries.f_Remove(pEntry); co_return 1; }; }
	auto rh4_w() { CEntry *pEntry = &mp_Entries[1]; return g_ActorSubscription / [this, pEntry, pDestroyed = pEntry->m_pDestroyed]() -> TCFuture<int> { if (*pDestroyed) co_return 0; (void)NProject::h4(); mp_Entries.f_Remove(pEntry); co_return 1; }; }
};
struct CApp : CActor { int mp_n = 0; operator int &() { mp_n = 1; return mp_n; } operator CApp *() { mp_n = 2; return nullptr; } };
struct COther : CActor
{
	CApp *mp_pApp = nullptr;
	void sh10_w() { CApp &App = *mp_pApp; auto &&Same = NProject::h10(App); }
	void sh11_w() { CApp &App = *mp_pApp; auto &&Same = NProject::h11(App); }
	void sh12_w() { CApp &App = *mp_pApp; auto &&Same = NProject::h12(App); }
	void sh15_w() { CApp &App = *mp_pApp; auto &&Same = NProject::h15(App); }
	void sh16_w() { CApp &App = *mp_pApp; auto &&Same = NProject::h16(App); }
	void sh25_w() { CApp &App = *mp_pApp; auto &&Same = NProject::h25(App); }
	void sh1_r() { CApp &App = *mp_pApp; auto &&Same = NProject::h1(App); }
};
