// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// D27: a member declared DMibReturnsReachable() (or DMibReturnsPart()) of a class declared an iterator
// (DMibEntryIterator) or of a view type (ViewTypes) gives what the iterator VIEWS, the collection it views: its lifetime
// is the collection holder's, not the iterator's, so a pointer to the current entry kept beyond the iterator's scope is no
// local-lifetime report. On any other type Reachable ties the result to the object. W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
struct CReg;
struct DMibEntryIterator CRegIterator
{
	DMibReturnsReachable() CReg *f_GetCurrent() const;
	void operator ++ ();
	explicit operator bool () const;
	CReg *m_pCurrent = nullptr;
};
struct CPlainIterator
{
	DMibReturnsReachable() CReg *f_GetCurrent() const;
	void operator ++ ();
	explicit operator bool () const;
	CReg *m_pCurrent = nullptr;
};
struct CReg
{
	CRegIterator f_GetChildIterator() const;
	CPlainIterator f_GetPlainIterator() const;
	void f_MoveChild(DMibUnlinksEntry CReg *_pChild, CReg *_pAfter);
};
void fg_Move(CReg &o_Parent, CReg &o_First, CReg const &_Included)
{
	auto pPrevious = &o_First;
	for (auto iChild = _Included.f_GetChildIterator(); iChild;)
	{
		auto pChild = iChild.f_GetCurrent();
		++iChild;
		o_Parent.f_MoveChild(pChild, pPrevious);
		pPrevious = pChild; // C: the entry belongs to the collection the iterator views
	}
}
void fg_MovePlain(CReg &o_Parent, CReg &o_First, CReg const &_Included)
{
	auto pPrevious = &o_First;
	for (auto iChild = _Included.f_GetPlainIterator(); iChild;)
	{
		auto pChild = iChild.f_GetCurrent();
		++iChild;
		o_Parent.f_MoveChild(pChild, pPrevious);
		pPrevious = pChild; // W: not declared an iterator, Reachable ties the result to the object
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'iChild' ends with its scope, but what refers to it is kept here in 'pPrevious', whic{{.*}}
	}
}
