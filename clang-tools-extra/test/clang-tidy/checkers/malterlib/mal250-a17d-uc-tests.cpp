// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Assignment 17d, U-C (the third engine audit): handing out an object that doesn't have its value yet is a read of
// it: a reference or pointer to it, or `this`, bound to a by-reference or pointer parameter, or captured by a closure
// that isn't spliced, while an annotated member of it hasn't been given its value, reports that member there.
#include "malterlib-actor-phase.h"
// Handing out an object after its annotated members have their values is no read before it: no report.
using namespace NMib::NConcurrency;
inline constexpr int gc_X = 1;
void fg_Need(DMibStaticStorage int const *_p);
template <typename F> int fg_Call(F &&_f) { return _f(); }
int fg_CallFn(NMib::NFunction::TCFunction<int ()> _f);
struct CFirst;
int fg_Register(CFirst *_p);
int fg_ReadRef(int const *const &_p);
struct CFirst
{
	CFirst() : m_p(&gc_X), m_i(fg_Register(this)) {} // C m_p has its value
	DMibStaticStorage int const *m_p = nullptr;
	int m_i;
};
struct CBody
{
	CBody() : m_p(&gc_X) { fg_CallFn([this] { fg_Need(m_p); return 0; }); } // C in the body
	DMibStaticStorage int const *m_p = nullptr;
};
struct CAfter
{
	DMibStaticStorage int const *m_p = &gc_X;
	int m_i = fg_Call([this] { fg_Need(m_p); return 0; }); // C a default member initializer after m_p
};
void k3() { CAfter c; (void)c; }
struct CRef
{
	CRef() : m_p(&gc_X), m_i(fg_ReadRef(m_p)) {} // C
	DMibStaticStorage int const *m_p = nullptr;
	int m_i;
};
struct CLater
{
	CLater() : m_i(fg_ReadRef(m_q)), m_p(&gc_X) {} // C m_q is no annotated member
	int m_i;
	int const *m_q = nullptr;
	DMibStaticStorage int const *m_p = nullptr;
};
struct CBefore
{
	CBefore() : m_i(fg_CallFn([this] { fg_Need(m_p); return 0; })), m_p(&gc_X) {} // W
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is read here before it is given its value{{.*}}
	int m_i;
	DMibStaticStorage int const *m_p = nullptr;
};
