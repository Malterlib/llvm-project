// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 333, stable finding 3: in list E an iterator root parameter, by
// value or reference to const, may be returned as it is or copied (lines
// marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
struct CIterator
{
	int const *m_pAt = nullptr;
	int const &operator * () const;
	CIterator &operator ++ ();
};
CIterator fg_Same(DMibReturnsPart() CIterator _It) { return _It; } // C (reported by d4c2d57ed50d)
CIterator fg_SameConst(DMibReturnsPart() CIterator const &_It) { return _It; } // C (reported by d4c2d57ed50d)
CIterator fg_Changed(DMibReturnsPart() CIterator _It)
{
	_It = CIterator();
	return _It; // W
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'fg_Changed' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
}
