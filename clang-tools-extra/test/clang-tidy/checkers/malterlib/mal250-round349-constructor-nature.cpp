// RUN: %check_clang_tidy -check-suffix=PHASE -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 349, stable-members findings 1-6: in a constructor or the destructor
// of M's class acting on `this` the same list A analysis runs as anywhere
// else (views through call results, made objects, built-in assignment and
// step results, xvalues, actor calls, pointers to members); only the verdict
// differs by the nature of what is found: that M is changed there is
// dropped, that a non-const view of it leaves is reported (lines marked // W
// must warn, // C must stay clean).
#include "malterlib-concurrency.h"
namespace NR349 { template <typename T> struct TCVector { TCVector(); TCVector(TCVector const &); TCVector(TCVector &&); T &operator [] (int); T const &operator [] (int) const; void f_Clear(); void f_Insert(T); TCVector *f_Self(); TCVector &operator=(TCVector const &); }; }
using CVector = NR349::TCVector<int>;
CVector *fg_Self(CVector &_Vector);
CVector &fg_Ref(CVector &_Vector);
void fg_Fill(CVector &_Vector);
void fg_Keep(DMibKeepsArgument CVector *_pVector);
void fg_KeepMoved(DMibKeepsArgument CVector &&_Vector);
struct CWrap { CWrap(CVector &_V); CWrap(); CWrap &operator=(CWrap const &); CVector *m_p; };
struct CTarget : CActor
{
	TCFuture<void> f_Keep(DMibKeepsArgument CVector *_pVector);
	TCFuture<void> f_Use(CVector *_pVector);
};
CVector *g_pVector;
struct CApp : CActor
{
	CApp()
	{
		// 1: through what a free function gives, and what is made of it.
		m_pA = fg_Self(m_Fixed); // W (not reported by 7a287ed2a9e1)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:3: warning: 'm_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in '{{.*}}
		m_pB = &fg_Ref(m_Fixed); // W (not reported by 7a287ed2a9e1)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:3: warning: 'm_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in '{{.*}}
		m_pC = m_Fixed.f_Self(); // W
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:3: warning: 'm_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in '{{.*}}
		m_Wrap = CWrap(m_Fixed); // W (not reported by 7a287ed2a9e1)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:12: warning: 'm_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in '{{.*}}
		CWrap Local(m_Fixed);
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:9: warning: 'm_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but is changed{{.*}}
		m_Wrap = Local; // W (not reported by 7a287ed2a9e1)
		m_pWrap = new CWrap(m_Fixed); // W (not reported by 7a287ed2a9e1)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:17: warning: 'm_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but is changed{{.*}}
		// 2: the result of a built-in write.
		m_pInt = &(m_Int = 1); // W (not reported by 7a287ed2a9e1)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:3: warning: 'm_Int' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in 'CA{{.*}}
		m_pInt2 = &++m_Int; // W (not reported by 7a287ed2a9e1)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:3: warning: 'm_Int' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in 'CA{{.*}}
		m_pInt3 = &(m_Ints[0] = 1); // W (not reported by 7a287ed2a9e1)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:3: warning: 'm_Ints' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in 'C{{.*}}
		// 3: an xvalue bound where it leaves.
		CVector &&rrLocal = static_cast<CVector &&>(m_Fixed);
		m_pD = &rrLocal; // W (not reported by 7a287ed2a9e1)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:3: warning: 'm_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in '{{.*}}
		fg_KeepMoved(static_cast<CVector &&>(m_Fixed)); // W (not reported by 7a287ed2a9e1)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:3: warning: 'm_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in '{{.*}}
		// Changes, dropped here, and what isn't a view of it.
		m_Int = 2; // C
		++m_Int; // C
		m_Fixed = CVector(); // C
		m_Fixed.f_Clear(); // C
		fg_Fill(m_Fixed); // C
		fg_Self(m_Fixed)->f_Clear(); // C changed through a view that stays here
		CVector Moved = static_cast<CVector &&>(m_Fixed); // C a move out, another object
		g_pVector = &Moved; // C
	}
	CApp(int) : m_rrView(static_cast<CVector &&>(m_Fixed)) {} // W (not reported by 7a287ed2a9e1): an xvalue bound to a reference member
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:23: warning: 'm_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in '{{.*}}
	CApp(TCActor<CTarget> const &_Target)
	{
		// 4: an actor call to a keeping parameter.
		_Target(&CTarget::f_Keep, &m_Fixed); // W (not reported by 7a287ed2a9e1)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:29: warning: 'm_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but is changed{{.*}}
		_Target(&CTarget::f_Use, &m_Fixed); // W (round 352): an actor call runs after the call returns, keeping what it is given
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:28: warning: 'm_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but is changed{{.*}}
		// 5: a pointer to the member applied to this.
		m_pE = &(this->*&CApp::m_Fixed); // W (not reported by 7a287ed2a9e1)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:3: warning: 'm_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in '{{.*}}
		(this->*&CApp::m_Fixed).f_Clear(); // C
	}
	CApp(char)
	{
		// 6: views that stay in its locals, through references to them.
		CVector *p = &m_Fixed;
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:3: warning: 'm_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but is changed{{.*}}
		auto &rp = p; // C (reported by 7a287ed2a9e1)
		rp->f_Clear(); // C
		CVector *q = nullptr;
		auto &rq = q;
		q = &m_Fixed;
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:3: warning: 'm_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but is changed{{.*}}
		rq->f_Clear(); // C
		CVector *r = &m_Fixed;
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:3: warning: 'm_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but is changed{{.*}}
		auto &rr1 = r; // C (reported by 7a287ed2a9e1)
		auto &rr2 = r;
		rr1->f_Clear(); // C
		m_pA = rr2; // W (reported at the first reference, rr1, by 7a287ed2a9e1): leaves through a second reference
	}
	DMibSetInConstructor CVector m_Fixed;
	DMibSetInConstructor int m_Int = 0;
	DMibSetInConstructor CVector m_Ints;
	CVector *m_pA = nullptr;
	CVector *m_pB = nullptr;
	CVector *m_pC = nullptr;
	CVector *m_pD = nullptr;
	CVector *m_pE = nullptr;
	int *m_pInt = nullptr;
	int *m_pInt2 = nullptr;
	int *m_pInt3 = nullptr;
	CWrap m_Wrap;
	CWrap *m_pWrap = nullptr;
	CVector &&m_rrView = static_cast<CVector &&>(*g_pVector);
};
