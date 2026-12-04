// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=NEW %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OLD %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: old}}" -- -I %S/Inputs

// Assignment 34 (the rest), item 2 (CONTRACTS.md §4 and §2.3 "Usability on real actors"): the misuses of
// DMibNotGivenBack, reported at the written declaration by both engines (declaration-level): on a coroutine, together
// with DMibReturnsPart on the same parameter (neither is credited), on a later declaration only, on a lambda's
// parameter, on what isn't a parameter, an override declared otherwise than what it overrides. `// W`: reported there;
// `// C`: allowed.
#include "malterlib-actor-phase.h"
#include "malterlib-not-given-back.h"
namespace NNgbMisuse
{
	struct CE { int m_V = 0; };
	struct CKey { CE *m_pEntry = nullptr; };
	CE g_E;
	// On a coroutine: what its future gives crosses a suspension before the caller sees it.
	TCFuture<CE *> fg_Coroutine(DMibNotGivenBack CKey const &_Key); // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:59: warning: '_Key' is declared not to be given back by 'fg_Coroutine' (DMibNotGivenBack), but 'fg_Coro{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:59: warning: '_Key' is declared not to be given back by 'fg_Coroutine' (DMibNotGivenBack), but 'fg_Coro{{.*}}
	template <typename t_CKey> TCFuture<CE *> fg_TemplateCoroutine(DMibNotGivenBack t_CKey const &_Key) // W of the instantiation, reported once
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:96: warning: '_Key' is declared not to be given back by 'fg_TemplateCoroutine' (DMibNotGivenBack), but {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:96: warning: '_Key' is declared not to be given back by 'fg_TemplateCoroutine' (DMibNotGivenBack), but {{.*}}
	{
		co_return &g_E;
	}
	inline auto g_Instantiated = &fg_TemplateCoroutine<CKey>;
	// Together with DMibReturnsPart on the same parameter: neither is credited.
	CE *fg_Both(DMibReturnsPart() DMibNotGivenBack CE *_p); // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:53: warning: '_p' is declared both to be what 'fg_Both' returns a part of (DMibReturnsPart) and not to {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:53: warning: '_p' is declared both to be what 'fg_Both' returns a part of (DMibReturnsPart) and not to {{.*}}
	// Not on the first declaration.
	CE *fg_Later(CKey const &_Key);
	CE *fg_Later(DMibNotGivenBack CKey const &_Key); // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:6: warning: 'fg_Later' has a parameter declared not to be given back (DMibNotGivenBack) here, but not {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:6: warning: 'fg_Later' has a parameter declared not to be given back (DMibNotGivenBack) here, but not {{.*}}
	// On a lambda's parameter.
	inline auto g_Lambda = [](DMibNotGivenBack CKey const &_Key) { return &g_E; }; // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:25: warning: a parameter of a lambda is declared not to be given back (DMibNotGivenBack), which on a la{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:25: warning: a parameter of a lambda is declared not to be given back (DMibNotGivenBack), which on a la{{.*}}
	// On what isn't a parameter.
	DMibNotGivenBack CE *g_pVariable = nullptr; // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:23: warning: 'g_pVariable' is declared with an annotation ('malterlib-not-given-back') on a declaration{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:23: warning: 'g_pVariable' is declared with an annotation ('malterlib-not-given-back') on a declaration{{.*}}
	struct CField { DMibNotGivenBack CE *m_p = nullptr; }; // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:39: warning: 'm_p' is declared with an annotation ('malterlib-not-given-back') on a declaration kind it{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:39: warning: 'm_p' is declared with an annotation ('malterlib-not-given-back') on a declaration kind it{{.*}}
	DMibNotGivenBack CE *fg_Function(CKey const &_Key); // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:23: warning: 'fg_Function' is declared with an annotation ('malterlib-not-given-back') on a declaration{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:23: warning: 'fg_Function' is declared with an annotation ('malterlib-not-given-back') on a declaration{{.*}}
	// An override declared otherwise than what it overrides.
	struct CBase
	{
		virtual CE *f_Find(DMibNotGivenBack CKey const &_Key);
		virtual CE *f_Other(CKey const &_Key);
		virtual CE *f_Same(DMibNotGivenBack CKey const &_Key);
	};
	struct CDerived : CBase
	{
		CE *f_Find(CKey const &_Key) override; // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:26: warning: '_Key' of 'f_Find' isn't declared not to be given back (DMibNotGivenBack) as the same para{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:26: warning: '_Key' of 'f_Find' isn't declared not to be given back (DMibNotGivenBack) as the same para{{.*}}
		CE *f_Other(DMibNotGivenBack CKey const &_Key) override; // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:44: warning: '_Key' of 'f_Other' isn't declared not to be given back (DMibNotGivenBack) as the same par{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:44: warning: '_Key' of 'f_Other' isn't declared not to be given back (DMibNotGivenBack) as the same par{{.*}}
		CE *f_Same(DMibNotGivenBack CKey const &_Key) override; // C
	};
	// Allowed: on any parameter of a function or a member function, of a result that can't refer too.
	bool fg_Exists(DMibNotGivenBack CKey const &_Key); // C
	CE *fg_Pointer(DMibNotGivenBack CKey const *_pKey, DMibNotGivenBack int _Index); // C
	struct CMap
	{
		CE *f_Find(DMibNotGivenBack CKey const &_Key) const; // C
		CMap(DMibNotGivenBack CKey const &_Key); // C
	};
	// (Fix list 6) a member of a class template annotated only on its definition outside the class: the misuse, at
	// the definition, once (the pattern), whether or not it is instantiated; a template that is instantiated too.
	template <typename t_CValue>
	struct TCKeyed
	{
		t_CValue *f_FindDefOnly(CKey const &_Key);
		t_CValue *f_FindDefOnlyUnused(CKey const &_Key);
	};
	template <typename t_CValue>
	t_CValue *TCKeyed<t_CValue>::f_FindDefOnly(DMibNotGivenBack CKey const &_Key) { return _Key.m_pEntry; } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:31: warning: 'f_FindDefOnly' has a parameter declared not to be given back (DMibNotGivenBack) here, but{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:31: warning: 'f_FindDefOnly' has a parameter declared not to be given back (DMibNotGivenBack) here, but{{.*}}
	template <typename t_CValue>
	t_CValue *TCKeyed<t_CValue>::f_FindDefOnlyUnused(DMibNotGivenBack CKey const &_Key) { return nullptr; } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:31: warning: 'f_FindDefOnlyUnused' has a parameter declared not to be given back (DMibNotGivenBack) her{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:31: warning: 'f_FindDefOnlyUnused' has a parameter declared not to be given back (DMibNotGivenBack) her{{.*}}
	inline CE *fg_UseKeyed(TCKeyed<CE> &_Map, CKey const &_Key) { return _Map.f_FindDefOnly(_Key); } // C
}
