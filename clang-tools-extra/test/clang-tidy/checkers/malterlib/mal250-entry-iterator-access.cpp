// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// A class declared an iterator (DMibEntryIterator): its `operator *`, `operator ->` and conversion operators give the entry it
// designates, a part of the collection it views, as a member declared DMibReturnsPart() or DMibReturnsReachable() does: a range-for
// over such an iterator object makes the iterator itself the loop's hidden `__begin`, and the entry it gives isn't a part of that
// local. On any other type the result is tied to the iterator. W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
struct CNode { int m_V; };
struct DMibEntryIterator CIter
{
	CNode &operator * () const;
	CNode *operator -> () const;
	operator CNode * () const;
	CIter &operator ++ ();
	bool operator != (CIter const &_Other) const;
	CIter begin() const;
	CIter end() const;
	CNode *m_pCurrent = nullptr;
};
struct CPlainIter
{
	CNode &operator * () const;
	operator CNode * () const;
	CPlainIter &operator ++ ();
	bool operator != (CPlainIter const &_Other) const;
	CPlainIter begin() const;
	CPlainIter end() const;
	CNode *m_pCurrent = nullptr;
};
struct CMap { CIter f_Entries(); CPlainIter f_Plain(); };
CNode *fg_RangeFor(CMap &_Map)
{
	CNode *pLast = nullptr;
	for (auto &Entry : _Map.f_Entries())
		pLast = &Entry;
	return pLast;
}
CNode *fg_Conversion(CMap &_Map)
{
	CNode *pLast = nullptr;
	for (auto iEntry = _Map.f_Entries(); iEntry != iEntry.end(); ++iEntry)
		pLast = iEntry;
	return pLast;
}
CNode *fg_RangeForPlain(CMap &_Map)
{
	CNode *pLast = nullptr;
	for (auto &Entry : _Map.f_Plain())
		pLast = &Entry;
// CHECK-MESSAGES: :[[@LINE-1]]:11: warning: '__begin1' ends with its scope, but what refers to it is kept here in 'pLast', which {{.*}}
	return pLast;
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: '__begin1' ends with its scope, but a view of it (its address, a reference to it or t{{.*}}
}
CNode *fg_ConversionPlain(CMap &_Map)
{
	CNode *pLast = nullptr;
	for (auto iEntry = _Map.f_Plain(); iEntry != iEntry.end(); ++iEntry)
		pLast = iEntry;
// CHECK-MESSAGES: :[[@LINE-1]]:11: warning: 'iEntry' ends with its scope, but what refers to it is kept here in 'pLast', which is{{.*}}
	return pLast;
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'iEntry' ends with its scope, but a view of it (its address, a reference to it or to {{.*}}
}
