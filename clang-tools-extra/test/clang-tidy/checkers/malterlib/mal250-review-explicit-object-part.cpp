// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// An accessor of a declared owner with an explicit object parameter (`this TCVector const &_Self`): its operand k is
// parameter k, the object parameter 0 (objectShift). partCall judged operand k against parameter k - 1, so the
// object parameter (an owner, which can give an element back) was judged for the first argument and the last
// parameter never: a part was taken for unproven (fg_Explicit, reported by the new engine only). The wrong ones are
// reported by both engines. Marks: // W wrong, // C correct code.
#include "malterlib-actor-phase.h"
namespace NR
{
	template <typename T> struct TCVector
	{
		T &operator [] (int _Index);
		T const &operator [] (int _Index) const;
		T const *f_GetFinal(int _Index) const;
		T const *f_GetSelf(this TCVector const &_Self, int _Index);
		T const *f_GetLike(this TCVector const &_Self, T const *_pLike);
		T const *f_GetBoth(this TCVector const &_Self, int _Index, T const *_pLike);
	};
}
int const *fg_Implicit(DMibReturnsPart() NR::TCVector<int> const &_Vector) { return _Vector.f_GetFinal(0); } // C
int const *fg_Explicit(DMibReturnsPart() NR::TCVector<int> const &_Vector) { return _Vector.f_GetSelf(0); } // C
int const *fg_Like(DMibReturnsPart() NR::TCVector<int> const &_Vector, int const *_p) { return _Vector.f_GetLike(_p); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:96: warning: 'fg_Like' is declared to return a part of what it is given (DMibReturnsPart), but{{.*}}
int const *fg_Both(DMibReturnsPart() NR::TCVector<int> const &_Vector, int const *_p) { return _Vector.f_GetBoth(0, _p); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:96: warning: 'fg_Both' is declared to return a part of what it is given (DMibReturnsPart), but{{.*}}
int const *fg_BothLocal(DMibReturnsPart() NR::TCVector<int> const &_Vector) { int Local = 0; return _Vector.f_GetBoth(0, &Local); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:101: warning: 'fg_BothLocal' is declared to return a part of what it is given (DMibReturnsPart), but{{.*}}
