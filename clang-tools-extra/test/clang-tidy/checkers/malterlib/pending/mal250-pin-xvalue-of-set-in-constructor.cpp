// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml'}}" -- -I %S/../Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/../Inputs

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
	void f_1() { fg_Read(fg_Move(m_v)); } // C [6.3.2]
	void f_2() { fg_Read(std::move(m_v)); } // C [6.3.2]
	void f_4() { fg_ReadInt(fg_Move(m_n)); } // C [6.3.2]
	void f_6() { (void)fg_Move(m_v); } // C [2.3.2] nothing takes it
	void f_7() { (void)fg_Move(m_v).f_Len(); } // C [6.3.2] a const member function
	void f_8() { TCVec<int> const &r = fg_Move(m_v); (void)r.f_Len(); } // C [6.3.2] bound to const
	void f_9() { TCVec<int> &&r = fg_Move(m_v); (void)r.f_Len(); } // C [6.3.2] a local rvalue reference is a view, only read
};
