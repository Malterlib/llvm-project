// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Assignment 71 (the phase rows; the fourth review's B'): what a constructor (its base constructors and member
// initializers included) stores into the object it makes is the object's content whatever the class's shape: a
// class with an empty base, a user destructor, a base whose constructor keeps the view, a user copy constructor, an
// implicit copy. Each keeps a const view of the collection, cast back and removed through. W: reported, C: not.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
using CMap = TCMap<int, int>;
struct CApp;
struct CTag {};
struct CRefPlain { CMap const *m_p; CRefPlain(CApp const &_App); };
struct CRefBase : CTag { CMap const *m_p; CRefBase(CApp const &_App); };
struct CRefDtor { CMap const *m_p; CRefDtor(CApp const &_App); ~CRefDtor() {} };
struct CRefInBase : CRefPlain { CRefInBase(CApp const &_App) : CRefPlain(_App) {} };
struct CRefCopy { CMap const *m_p; CRefCopy(CApp const &_App); CRefCopy(CRefCopy const &_Other) : m_p(_Other.m_p) {} };
struct CRefMutable { mutable int m_Uses = 0; CMap const *m_p; CRefMutable(CApp const &_App); };
struct CRefDerivedOwn : CTag { int m_Other = 0; CMap const *m_p; CRefDerivedOwn(CApp const &_App); };
struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) CMap mp_Items;
	void f_C1() { CRefPlain Ref(*this); const_cast<CMap *>(Ref.m_p)->f_Clear(); } // W (control)
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: the const of a collection is cast away here, through a view the names rule can't follow to its name (names rule N1f)
	void f_C2() { CRefBase Ref(*this); const_cast<CMap *>(Ref.m_p)->f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: the const of a collection is cast away here, through a view the names rule can't follow to its name (names rule N1f)
	void f_C3() { CRefDtor Ref(*this); const_cast<CMap *>(Ref.m_p)->f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: the const of a collection is cast away here, through a view the names rule can't follow to its name (names rule N1f)
	void f_C7() { CRefInBase Ref(*this); const_cast<CMap *>(Ref.m_p)->f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: the const of a collection is cast away here, through a view the names rule can't follow to its name (names rule N1f)
	void f_C10() { CRefMutable Ref(*this); const_cast<CMap *>(Ref.m_p)->f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: the const of a collection is cast away here, through a view the names rule can't follow to its name (names rule N1f)
	void f_C11() { CRefDerivedOwn Ref(*this); const_cast<CMap *>(Ref.m_p)->f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: the const of a collection is cast away here, through a view the names rule can't follow to its name (names rule N1f)
	void f_P2() { CRefCopy Ref(*this); CRefCopy Copy(Ref); const_cast<CMap *>(Copy.m_p)->f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: the const of a collection is cast away here, through a view the names rule can't follow to its name (names rule N1f)
	void f_P4() { CRefDtor Ref(*this); CRefDtor Copy(Ref); const_cast<CMap *>(Copy.m_p)->f_Clear(); } // W (an implicit copy)
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: the const of a collection is cast away here, through a view the names rule can't follow to its name (names rule N1f)
	// Only read through the kept view: no report.
	void f_R1() { CRefBase Ref(*this); (void)Ref.m_p->f_FindSmallestKey(); } // C
	void f_R2() { CRefInBase Ref(*this); (void)Ref.m_p->f_FindSmallestKey(); } // C
};
CRefPlain::CRefPlain(CApp const &_App) : m_p(&_App.mp_Items) {}
CRefBase::CRefBase(CApp const &_App) : m_p(&_App.mp_Items) {}
CRefDtor::CRefDtor(CApp const &_App) : m_p(&_App.mp_Items) {}
CRefCopy::CRefCopy(CApp const &_App) : m_p(&_App.mp_Items) {}
CRefMutable::CRefMutable(CApp const &_App) : m_p(&_App.mp_Items) {}
CRefDerivedOwn::CRefDerivedOwn(CApp const &_App) : m_p(&_App.mp_Items) {}
