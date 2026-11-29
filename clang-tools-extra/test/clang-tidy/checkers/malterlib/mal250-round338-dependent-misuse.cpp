// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 338, stable-members finding 1: every declaration-level misuse rule is
// decided on the instantiation when the written declaration's types are
// dependent, and reported once at the written declaration: DMibReturnsPart's
// slot, by-value and owner-result misuses in the function, member and
// parameter forms, and DMibStaticStorage's (lines marked // W must warn, // C
// must stay clean).
#include "malterlib-actor-phase.h"
// The parameter form.
template <typename T> T fg_Slot(DMibReturnsPart() T const &_p) { return _p; } // W (not reported by 4ee9b306f758); of T a pointer, since round 344 not a misuse but the value the slot holds, its load returned refused
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: '_p' is declared to be what 'fg_Slot' returns a part of (DMibReturnsPart), but 'fg_Slot' r{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:73: warning: 'fg_Slot' is declared to return a part of what it is given (DMibReturnsPart), but what it{{.*}}
template <typename T> int const *fg_ByValue(DMibReturnsPart() T _Value) { return nullptr; } // W (not reported by 4ee9b306f758)
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: '_Value' is declared to be what 'fg_ByValue' returns a part of (DMibReturnsPart), but it i{{.*}}
template <typename R> R fg_Result(DMibReturnsPart() int const *_p) { return R(); } // W (not reported by 4ee9b306f758)
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: '_p' is declared to be what 'fg_Result' returns a part of (DMibReturnsPart), but 'fg_Resul{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:77: warning: 'fg_Result' is declared to return a part of what it is given (DMibReturnsPart), but what i{{.*}}
template <typename T> T const *fg_Fine(DMibReturnsPart() T const &_p) { return &_p; } // C
int const *fg_Use(int const *const &_p, int _Value)
{
	fg_ByValue(_Value);
	fg_ByValue(&_Value);
	fg_Result<int>(nullptr);
	fg_Result<int const *>(nullptr);
	fg_Fine(_Value);
	(void)fg_Slot(_Value);
	return fg_Slot(_p);
}
// The member form.
template <typename T> struct THolder
{
	DMibReturnsPart(mp_Slot) T f_Get() const { return mp_Slot; } // W (not reported by 4ee9b306f758)
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'f_Get' is declared to return a part of its member 'mp_Slot' (DMibReturnsPart), which is a{{.*}}
	T mp_Slot;
};
template <typename R> struct TResult
{
	DMibReturnsPart() R f_Get() const { return R(); } // W (not reported by 4ee9b306f758)
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'f_Get' is declared to return a part of what it is given (DMibReturnsPart), but it returns{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:45: warning: 'f_Get' is declared to return a part of what it is given (DMibReturnsPart), but what it re{{.*}}
	int m_Value = 0;
};
template <typename T> struct TFine
{
	DMibReturnsPart(mp_Value) T const *f_Get() const { return &mp_Value; } // C
	T mp_Value;
};
template struct THolder<int const *>;
template struct THolder<int *>;
template struct TResult<int>;
template struct TFine<int>;
template struct TFine<int *>;
// DMibStaticStorage, a reference to a pointer once instantiated.
template <typename T> DMibStaticStorage T const &fg_Static(); // W (not reported by 4ee9b306f758)
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'fg_Static' is declared to point to what has static storage duration (DMibStaticStorage), {{.*}}
template <typename T> void fg_StaticParameter(DMibStaticStorage T const &_Value) {} // W
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: '_Value' is declared to point to what has static storage duration (DMibStaticStorage), but{{.*}}
void fg_UseStatic()
{
	(void)fg_Static<int *>();
	(void)fg_Static<int>();
	fg_StaticParameter<int *>(nullptr);
}
