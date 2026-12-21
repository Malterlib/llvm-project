// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// A DMibSetInConstructor member as an xvalue is judged by what receives it, whatever the spelling (N3, N4, ruling R57): bound to
// a reference to const or only read it is a read; bound to an rvalue reference, or used to make or assign a value, a change.
#include "malterlib-concurrency.h"
template <typename T> struct TCVec { TCVec(); TCVec(TCVec const &); TCVec(TCVec &&); TCVec &operator = (TCVec &&); TCVec &operator = (TCVec const &); int f_Len() const; int f_Take() &&; };
void fg_Read(TCVec<int> const &_v);
void fg_ReadInt(int const &_n);
void fg_Sink(TCVec<int> &&_v);
void fg_Value(TCVec<int> _v);
inline TCVec<int> g_v;
struct CMade : CActor
{
	DMibSetInConstructor TCVec<int> m_v;
	DMibSetInConstructor int m_n = 0;
	void f_3() { fg_Read(static_cast<TCVec<int> &&>(m_v)); } // C [6.3.2]
	void f_21() { fg_Sink(fg_Move(m_v)); } // W [6.3.2]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:24: warning: 'm_v' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in 'f_21', or given where it can be; c{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:24: warning: 'm_v' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in 'f_21', or given where it can be; c{{.*}}
	void f_22() { fg_Value(fg_Move(m_v)); } // W [6.3.2] makes a value of it
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:25: warning: 'm_v' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in 'f_22', or given where it can be; c{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:25: warning: 'm_v' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in 'f_22', or given where it can be; c{{.*}}
	void f_23() { TCVec<int> v = fg_Move(m_v); (void)v; } // W [6.3.2]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:31: warning: 'm_v' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in 'f_23', or given where it can be; c{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:31: warning: 'm_v' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in 'f_23', or given where it can be; c{{.*}}
	void f_24() { g_v = std::move(m_v); } // W [6.3.2]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:22: warning: 'm_v' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in 'f_24', or given where it can be; c{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:22: warning: 'm_v' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in 'f_24', or given where it can be; c{{.*}}
	void f_25() { (void)fg_Move(m_v).f_Take(); } // W [6.3.2] the overload the xvalue selects isn't const
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:22: warning: 'm_v' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in 'f_25', or given where it can be; c{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:22: warning: 'm_v' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in 'f_25', or given where it can be; c{{.*}}
	void f_26() { TCVec<int> &&r = fg_Move(m_v); fg_Sink(static_cast<TCVec<int> &&>(r)); } // W [6.3.2]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: 'm_v' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in 'f_26', or given where it can be; c{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: 'm_v' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in 'f_26', or given where it can be; c{{.*}}
};
