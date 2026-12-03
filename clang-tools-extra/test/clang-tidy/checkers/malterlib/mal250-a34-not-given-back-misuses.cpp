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
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:59: warning: '_Key' is declared not to be given back by 'fg_Coroutine' (DMibNotGivenBack), but 'fg_Coroutine' is {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:59: warning: '_Key' is declared not to be given back by 'fg_Coroutine' (DMibNotGivenBack), but 'fg_Coroutine' is {{.*}}
	template <typename t_CKey> TCFuture<CE *> fg_TemplateCoroutine(DMibNotGivenBack t_CKey const &_Key) // W of the instantiation, reported once
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:96: warning: '_Key' is declared not to be given back by 'fg_TemplateCoroutine' (DMibNotGivenBack), but 'fg_Templa{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:96: warning: '_Key' is declared not to be given back by 'fg_TemplateCoroutine' (DMibNotGivenBack), but 'fg_Templa{{.*}}
	{
		co_return &g_E;
	}
	inline auto g_Instantiated = &fg_TemplateCoroutine<CKey>;
	// Together with DMibReturnsPart on the same parameter: neither is credited.
	CE *fg_Both(DMibReturnsPart() DMibNotGivenBack CE *_p); // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:53: warning: '_p' is declared both to be what 'fg_Both' returns a part of (DMibReturnsPart) and not to be given b{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:53: warning: '_p' is declared both to be what 'fg_Both' returns a part of (DMibReturnsPart) and not to be given b{{.*}}
	// Not on the first declaration.
	CE *fg_Later(CKey const &_Key);
	CE *fg_Later(DMibNotGivenBack CKey const &_Key); // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:6: warning: 'fg_Later' has a parameter declared not to be given back (DMibNotGivenBack) here, but not where 'fg_{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:6: warning: 'fg_Later' has a parameter declared not to be given back (DMibNotGivenBack) here, but not where 'fg_{{.*}}
	// On a lambda's parameter.
	inline auto g_Lambda = [](DMibNotGivenBack CKey const &_Key) { return &g_E; }; // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:25: warning: a parameter of a lambda is declared not to be given back (DMibNotGivenBack), which on a lambda is a {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:25: warning: a parameter of a lambda is declared not to be given back (DMibNotGivenBack), which on a lambda is a {{.*}}
	// On what isn't a parameter.
	DMibNotGivenBack CE *g_pVariable = nullptr; // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:23: warning: 'g_pVariable' is declared with an annotation ('malterlib-not-given-back') on a declaration kind it i{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:23: warning: 'g_pVariable' is declared with an annotation ('malterlib-not-given-back') on a declaration kind it i{{.*}}
	struct CField { DMibNotGivenBack CE *m_p = nullptr; }; // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:39: warning: 'm_p' is declared with an annotation ('malterlib-not-given-back') on a declaration kind it isn't for{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:39: warning: 'm_p' is declared with an annotation ('malterlib-not-given-back') on a declaration kind it isn't for{{.*}}
	DMibNotGivenBack CE *fg_Function(CKey const &_Key); // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:23: warning: 'fg_Function' is declared with an annotation ('malterlib-not-given-back') on a declaration kind it i{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:23: warning: 'fg_Function' is declared with an annotation ('malterlib-not-given-back') on a declaration kind it i{{.*}}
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
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:26: warning: '_Key' of 'f_Find' isn't declared not to be given back (DMibNotGivenBack) as the same parameter of '{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:26: warning: '_Key' of 'f_Find' isn't declared not to be given back (DMibNotGivenBack) as the same parameter of '{{.*}}
		CE *f_Other(DMibNotGivenBack CKey const &_Key) override; // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:44: warning: '_Key' of 'f_Other' isn't declared not to be given back (DMibNotGivenBack) as the same parameter of {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:44: warning: '_Key' of 'f_Other' isn't declared not to be given back (DMibNotGivenBack) as the same parameter of {{.*}}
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
}
