// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 351, stable-members finding 1: list A keeps no alias table of its
// own: a local reference that stands for a local holding a view of M (by
// the shared designation of its initializer) is another name for it whatever
// `const` the reference or the slot carries; what the view can change is
// told by the pointee's constness alone (lines marked // W must warn, // C
// must stay clean).
#include "malterlib-actor-phase.h"
namespace NR351 { template <typename T> struct TCVector { T &operator [] (int); T const &operator [] (int) const; void f_Clear(); void f_Size() const; }; }
using CVector = NR351::TCVector<int>;
CVector *g_pVector;
struct CApp : CActor
{
	CApp()
	{
		CVector *pLocal = nullptr;
		auto const &crpLocal = pLocal;
		pLocal = &mp_Fixed;
		g_pVector = crpLocal; // W (not reported by 81043598c645): the view leaves through a reference to const
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in {{.*}}
		CVector *pOther = &mp_Fixed;
		CVector *const &crpOther = pOther; // C (reported here by 81043598c645): another name, followed
		crpOther->f_Clear(); // C a change while it is made
		g_pVector = crpOther; // W (not reported by 81043598c645): leaves
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in {{.*}}
	}
	void f_Change()
	{
		CVector *pLocal = nullptr;
		auto const &crpLocal = pLocal;
		pLocal = &mp_Fixed;
		crpLocal->f_Clear(); // W (not reported by 81043598c645): changed through a reference to const pointer
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in {{.*}}
		CVector *pOther = &mp_Fixed;
		CVector *const &crpOther = pOther; // C (reported here by 81043598c645): another name, followed
		crpOther->f_Size(); // C a const call
		crpOther->f_Clear(); // W (not reported by 81043598c645)
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in {{.*}}
		CVector const *pConst = &mp_Fixed;
		auto const &crpConst = pConst;
		crpConst->f_Size(); // C the pointee is const
		CVector *pPlain = nullptr;
		CVector *&rpPlain = pPlain;
		pPlain = &mp_Fixed;
		rpPlain->f_Clear(); // W the non-const alias
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in {{.*}}
	}
	DMibSetInConstructor CVector mp_Fixed;
};
