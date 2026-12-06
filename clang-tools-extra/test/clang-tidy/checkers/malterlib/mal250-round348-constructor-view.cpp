// RUN: %check_clang_tidy -check-suffix=PHASE -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 348, stable-members note (a rule change): list A's constructor
// exemption narrowed back to RULES section 2. In a constructor or the
// destructor of M's class acting on `this`, writes to M and non-const calls
// on M are exempt; a non-const view of M that leaves the constructor is
// reported there: stored in a member or a global (member initializers and
// default member initializers included), returned, captured by a closure
// that leaves, given to a callee that keeps it. A const view, or one that
// stays in the constructor's locals, is fine (lines marked // W must warn,
// // C must stay clean).
#include "malterlib-actor-phase.h"
namespace NR348 { template <typename T> struct TCVector { T &operator [] (int); T const &operator [] (int) const; void f_Clear(); void f_Insert(T); }; }
using CVector = NR348::TCVector<int>;
CVector *g_pVector;
void fg_Keep(DMibKeepsArgument CVector *_pVector);
void fg_Use(CVector *_pVector);
struct CApp : CActor
{
	CApp() : m_pInit(&m_Fixed) // W (not reported by 5714b1ede0bb): a member initializer
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:19: warning: 'm_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but {{.*}}
	{
		m_pAlias = &m_Fixed; // W (not reported by 5714b1ede0bb): stored in a member
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:3: warning: 'm_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but {{.*}}
		g_pVector = &m_Fixed; // W (not reported by 5714b1ede0bb): stored in a global
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:3: warning: 'm_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but {{.*}}
		m_Fixed.f_Insert(1); // C a non-const call while it is made
		m_Fixed[0] = 2; // C a write while it is made
		CVector *pLocal = &m_Fixed; // C stays in the constructor's locals
		pLocal->f_Clear(); // C
		CVector const *pConst = &m_Fixed; // C a const view
		m_pConst = pConst; // C
		CVector *pOther = nullptr;
		auto &rpOther = pOther;
		rpOther = &m_Fixed; // C stays in the constructor's locals, through a local reference
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:3: warning: 'm_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but is changed{{.*}}
		g_pVector = rpOther; // W (not reported by 5714b1ede0bb): leaves through the local reference
		fg_Keep(&m_Fixed); // W (not reported by 5714b1ede0bb): given to a callee that keeps it
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:3: warning: 'm_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but {{.*}}
		fg_Use(&m_Fixed); // C given to a callee that doesn't keep it
		m_fChange = [pFixed = &m_Fixed] { pFixed->f_Clear(); }; // W (not reported by 5714b1ede0bb): captured by a closure that leaves
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:25: warning: 'm_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but is changed{{.*}}
		[&] { m_Fixed.f_Clear(); }(); // C a lambda called there
	}
	void f_Change() { m_pAlias->f_Clear(); m_pInit->f_Clear(); m_pDefault->f_Clear(); }
	DMibSetInConstructor CVector m_Fixed;
	CVector *m_pAlias = nullptr;
	CVector *m_pInit;
	CVector *m_pDefault = &m_Fixed; // W (not reported by 5714b1ede0bb): a default member initializer
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:24: warning: 'm_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but {{.*}}
	CVector const *m_pConst = nullptr;
	NMib::NFunction::TCFunction<void ()> m_fChange;
};
