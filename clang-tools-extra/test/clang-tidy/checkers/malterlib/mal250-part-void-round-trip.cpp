// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// DMibReturnsPart: a pointer that comes back out of a round trip through void (a cast to `void *` and back, each keeping the
// object and the address: castKeepsObject) designates what it did before, the SAME designation, so every question asked of the
// pointer is asked of the round trip's result as of the pointer: a pointer to a whole member stepped names nothing (it leaves
// the object), a pointer to an element stepped stays in its array. W: reported, C: clean.
#include "malterlib-actor-phase.h"
struct CPlain { int m_Value; };
struct CBox { CPlain m_Plain; CPlain m_Array[2]; };
CPlain *fa1(DMibReturnsPart() CBox &_r) { CPlain *pLocal = &_r.m_Plain; ++pLocal; return pLocal; } // W: a whole member stepped
// CHECK-MESSAGES: :[[@LINE-1]]:90: warning: 'fa1' is declared to return a part of what it is given (DMibReturnsPart), but what it{{.*}}
CPlain *fa2(DMibReturnsPart() CBox &_r) { CPlain *pLocal = static_cast<CPlain *>(static_cast<void *>(&_r.m_Plain)); ++pLocal; return pLocal; } // W: the same through a round trip
// CHECK-MESSAGES: :[[@LINE-1]]:134: warning: 'fa2' is declared to return a part of what it is given (DMibReturnsPart), but what it{{.*}}
CPlain *fa3(DMibReturnsPart() CBox &_r) { CPlain *pLocal = static_cast<CPlain *>(static_cast<void *>(&_r.m_Plain)); return pLocal; } // C: not stepped
CPlain *fa4(DMibReturnsPart() CBox &_r) { CPlain *pLocal = static_cast<CPlain *>(static_cast<void *>(&_r.m_Array[0])); ++pLocal; return pLocal; } // C: an element stepped
CPlain *fa5(DMibReturnsPart() CBox &_r) { CPlain *pLocal = static_cast<CPlain *>(static_cast<void *>(_r.m_Array)); return pLocal + 1; } // C: the array decayed
// A round trip through a base class (to the base subobject of the object a pointer is to, and back) gives back the same
// designation: an element of an array stays one, which a step keeps inside; a whole member stays one, which a step leaves.
struct CPlainBase { int m_Base; };
struct CDerived : CPlainBase { int m_Value; };
struct CBoxB { CDerived m_Plain; CDerived m_Array[2]; };
int fg_Index();
struct CHolder
{
	CBoxB m_Box;
	DMibReturnsPart(m_Box) CDerived *f_Element() { CDerived *pLocal = static_cast<CDerived *>(static_cast<CPlainBase *>(&m_Box.m_Array[fg_Index() - 1])); ++pLocal; return pLocal; } // C: an element, stepped
	DMibReturnsPart(m_Box) CDerived *f_Decay() { CDerived *pLocal = static_cast<CDerived *>(static_cast<CPlainBase *>(m_Box.m_Array)); ++pLocal; return pLocal; } // C: the first element, stepped
	DMibReturnsPart(m_Box) CDerived *f_Whole() { CDerived *pLocal = static_cast<CDerived *>(static_cast<CPlainBase *>(&m_Box.m_Plain)); ++pLocal; return pLocal; } // W: a whole member, stepped
// CHECK-MESSAGES: :[[@LINE-1]]:151: warning: 'f_Whole' is declared to return a part of what it is given (DMibReturnsPart), but wha{{.*}}
};
