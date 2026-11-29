// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 351, stable-members finding 2: the kept-argument and kept-object
// test of list A runs everywhere, not only while M's object is made: a
// non-const view of M given to a parameter or explicit object declared
// DMibKeepsArgument is a view that leaves, also where the const-twin
// allowance would accept the call (lines marked // W must warn, // C must
// stay clean).
#include "malterlib-actor-phase.h"
namespace NT { template <typename T> struct TCVector {
	T &operator [] (int); T const &operator [] (int) const;
	void f_Keep(this TCVector &_Self DMibKeepsArgument); void f_Keep(this TCVector const &_Self);
	void f_Look(this TCVector &_Self); void f_Look(this TCVector const &_Self);
	void f_Clear(); T *m_pData; }; }
using CVector = NT::TCVector<int>;
void fg_Keep(CVector &_V DMibKeepsArgument);
void fg_Keep(CVector const &_V);
void fg_Look(CVector &_V);
void fg_Look(CVector const &_V);
struct CApp : CPhaseActor
{
	void f_Kept()
	{
		fg_Keep(mp_Fixed); // W (not reported by 81043598c645): a keeping parameter, though a const twin exists
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in {{.*}}
		mp_Fixed.f_Keep(); // W (not reported by 81043598c645): a keeping explicit object, though a const twin exists
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in {{.*}}
		fg_Look(mp_Fixed); // W (audit of the differential) the const twin allowance of a declared owner
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but{{.*}}
		mp_Fixed.f_Look(); // W (audit of the differential)
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but{{.*}}
	}
	DMibSetInConstructor CVector mp_Fixed;
};
