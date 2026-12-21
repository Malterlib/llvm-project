// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// What is stored into a DMibOwnedPart member is what the class may own (R54): null, new storage, what another owner released, a
// part of the same object, or another object's such member that is given another value or ends with it. A class with such a
// member and no DMibSharedPart has its copies deleted or written (R56, B5).
#include "malterlib-actor-phase.h"
struct CNode { int m_V = 0; };
inline CNode g_Node;
DMibFreshStorage CNode *fg_New();
CNode *fg_Find();
struct CGives { DMibReleasesOwned CNode *f_Detach(); CNode *f_Get() const; };
struct COwner
{
	DMibOwnedPart CNode *m_p = nullptr;
	DMibOwnedPart CNode *m_pOther = nullptr;
	DMibOwnedPart CNode *m_ap[2] = {};
	CNode m_Inline;
	COwner() = default;
	COwner(COwner const &) = delete;
	COwner &operator = (COwner const &) = delete;
	COwner(COwner &&_Other) : m_p(_Other.m_p) { _Other.m_p = nullptr; } // C [6.4.8] taken over
	~COwner();
	void f_1() { m_p = nullptr; } // C [6.4.8]
	void f_2() { m_p = new CNode; m_ap[0] = new CNode; } // C [6.4.8]
	void f_3() { m_p = fg_New(); } // C [6.4.8] declared new storage
	void f_4(CGives &_Gives) { m_p = _Gives.f_Detach(); } // C [6.4.8] released by another owner
	void f_5() { m_p = m_pOther; m_pOther = nullptr; } // C [6.4.8] a part of the same object
	void f_6(COwner &_Other) { m_p = _Other.m_p; _Other.m_p = nullptr; } // C [6.4.8]
	void f_7() { CNode *p = new CNode; p->m_V = 1; m_p = p; } // C [6.4.8] through a local
	void f_8() { m_p = &m_Inline; } // C [6.4.8] a part of the object
};
struct CDeletedCopy { CDeletedCopy(CDeletedCopy const &) = delete; CDeletedCopy &operator = (CDeletedCopy const &) = delete; DMibOwnedPart CNode *m_p = nullptr; }; // C [6.4.8]
struct CWrittenCopy { CWrittenCopy(CWrittenCopy const &_o) : m_p(new CNode(*_o.m_p)) {} CWrittenCopy &operator = (CWrittenCopy const &_o) { *m_p = *_o.m_p; return *this; } DMibOwnedPart CNode *m_p; }; // C [6.4.8]
struct CPlainPointer { CNode *m_p = nullptr; }; // C [6.4.8]
