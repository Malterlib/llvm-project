// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=NEW %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OLD %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: old}}" -- -I %S/Inputs

// Fix list (the new engine crashed on Linux in flow::nonOdrConstant -> VarDecl::evaluateValueImpl, from CLowering::castOf,
// on programs that include libstdc++'s <memory> or <vector>; reproduced on this Mac): a constant read without an odr-use
// whose name refers to a declaration without the initializer (a static data member defined outside its class, of a
// template too; an `extern` declaration) is evaluated on the declaration that has it. `// W` reported, `// C` clean.
#include "malterlib-actor-phase.h"
namespace NRedeclared
{
	struct CPlain { int m_Value; };
	CPlain g_X;
	CPlain g_Y;
	void fg_Need(DMibStaticStorage CPlain const *_p);
	// The declaration a name refers to has no initializer: a static data member defined outside its class, a template's
	// too, an `extern` declaration. Its constant is evaluated on the declaration that has the initializer.
	template <typename T> struct TTraits { static const T s_Max = T(5); static const T s_Min; static CPlain const *const ms_p; };
	template <typename T> const T TTraits<T>::s_Max;
	template <typename T> const T TTraits<T>::s_Min = T(1);
	template <typename T> CPlain const *const TTraits<T>::ms_p = &g_X;
	struct CHolder { static constexpr CPlain const *ms_p = &g_Y; };
	extern const int g_ExternConst;
	const int g_ExternConst = 7;
	// The forms of fix list 2, each a constant pointer that must still fold to its value where it is named.
	struct CForms
	{
		static constexpr CPlain const *ms_pInClass = &g_X; // also defined outside the class without an initializer
		static constexpr CPlain const *ms_pConstexpr = &g_Y;
		static inline constexpr CPlain const *ms_pInline = &g_X;
		static CPlain const *const ms_pOutOfClass;
	};
	constexpr CPlain const *CForms::ms_pInClass;
	CPlain const *const CForms::ms_pOutOfClass = &g_Y;
	template <typename T> constexpr CPlain const *tv_p = &g_X;
	extern const int g_ExternLater;
	int fg_ReadLater() { return g_ExternLater; }
	const int g_ExternLater = 9;
	void fg_Forms()
	{
		fg_Need(CForms::ms_pInClass); // C defined outside its class without an initializer: folds
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:11: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given{{.*}}
		fg_Need(CForms::ms_pConstexpr); // C a constexpr static member
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:11: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given{{.*}}
		fg_Need(CForms::ms_pInline); // C an inline static member
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:11: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given{{.*}}
		fg_Need(tv_p<int>); // C a variable template
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:11: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given{{.*}}
		fg_Need(CForms::ms_pOutOfClass); // W initialized outside its class: not a constant where it is named, an unannotated variable
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:11: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:11: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given{{.*}}
	}
	int fg_Numbers()
	{
		fg_Need(&g_X); // C
		int a = TTraits<int>::s_Max;
		long b = TTraits<long>::s_Min;
		extern const int g_ExternConst;
		return a + int(b) + g_ExternConst;
	}
	void fg_Pointers(CPlain const *_p)
	{
		fg_Need(TTraits<int>::ms_p); // W read as a variable (its initializer is outside the class: not a constant where it is named), unannotated
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:11: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:11: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given{{.*}}
		fg_Need(CHolder::ms_p); // C a constant, its value (the old engine reports it: a spelling the lowering normalizes)
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:11: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given{{.*}}
		fg_Need(_p); // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:11: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:11: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given{{.*}}
	}
}
