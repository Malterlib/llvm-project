// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// D2: a call of a closure held in a local is a call of its body: its result is what the body returns of its captures,
// translated through the closure object (its `this` capture, its by-copy members, what its by-reference members refer
// to). The closure's body is lowered as the closure's own root, its `this` the object it captured. W: reported, C: not.
// A member stepped on a place of another class is never the root's own local's (NG).
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
using CMap = NMib::NContainer::TCMap<int, int>;
struct CState { DMibActorEntries(Destroy) CMap m_Items; };
struct CHolder { DMibActorEntries(Destroy) CMap m_Items; };
struct CDerivedHolder : CHolder { int m_Count = 0; };
struct COther { int m_Value = 0; };

namespace NL
{
	struct CApp : CPhaseActor
	{
		DMibActorEntries(Destroy) CMap mp_A;
		DMibActorEntries(Destroy) CMap mp_B;
		CMap mp_Other;
		void f_L1()
		{
			auto fPick = [this](int _n) -> CMap const & { return mp_A; };
			const_cast<CMap &>(fPick(5)).f_Clear(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_A' is declared to lose entries only in Destroy, but the const of a view of it is cast away here (names rule N1f)
		}
		void f_L2()
		{
			auto fPick = [this](auto const &_Self, int _n) -> CMap const & { return mp_A; };
			const_cast<CMap &>(fPick(fPick, 5)).f_Clear(); // W (generic: the specialization's body)
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: the const of a collection is cast away here, through a view the names rule can't follow to its name (names rule N1f)
		}
		void f_L3()
		{
			auto fPick = [this](auto const &_Self, int _n) -> CMap const & { return _n > 2 ? _Self(_Self, _n - 1) : mp_B; };
			const_cast<CMap &>(fPick(fPick, 5)).f_Clear(); // W (recursive: the least fixed point)
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: the const of a collection is cast away here, through a view the names rule can't follow to its name (names rule N1f)
		}
		void f_L4()
		{
			auto fG = [this]() -> CMap const & { return mp_A; };
			CMap const &R = fG();
			const_cast<CMap &>(R).f_Clear(); // W (through a local reference)
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_A' is declared to lose entries only in Destroy, but the const of a view of it is cast away here (names rule N1f)
		}
		void f_L5()
		{
			CMap const *pKept = &mp_A;
			auto fG = [&pKept]() -> CMap const * { return pKept; };
			const_cast<CMap *>(fG())->f_Clear(); // W (a by-reference capture: what the closure's member refers to)
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_A' is declared to lose entries only in Destroy, but the const of a view of it is cast away here (names rule N1f)
		}
		void f_L6()
		{
			CMap const *pKept = &mp_A;
			NMib::NStr::CStr Name;
			auto fG = [pKept, Name]() -> CMap const * { return pKept; };
			const_cast<CMap *>(fG())->f_Clear(); // W (a closure of a class capture: a cell where it is called)
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_A' is declared to lose entries only in Destroy, but the const of a view of it is cast away here (names rule N1f)
		}
		void f_L7()
		{
			auto fG = [this]() -> CMap const & { return mp_Other; };
			const_cast<CMap &>(fG()).f_Clear(); // W (another member) [switch R3 section 10]
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: the const of a collection is cast away here, through a view the names rule can't follow to its name (names rule N1f)
		}
		void f_L8()
		{
			auto fG = [this]() -> CMap const & { return mp_A; };
			(void)fG().f_FindEqual(1); // C (a read)
		}
		DMibActorPhase(Destroy) void f_L9()
		{
			auto fG = [this]() -> CMap const & { return mp_A; };
			const_cast<CMap &>(fG()).f_Clear(); // W (in its phase) [switch R3 section 10]
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_A' is declared to lose entries only in Destroy, but the const of a view of it is cast away here (names rule N1f)
		}
		void f_L10()
		{
			CState Local;
			auto fG = [&Local]() -> CMap & { return Local.m_Items; };
			fG().f_Clear(); // W (the root's own local, by what the reference member refers to) [switch R3 D5]
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		}
		void f_L11()
		{
			CMap const *pKept = &mp_Other;
			auto fG = [&pKept]() -> CMap const * { return pKept; };
			const_cast<CMap *>(fG())->f_Clear(); // W (a by-reference capture of another member) [switch R3 section 10]
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: the const of a collection is cast away here, through a view the names rule can't follow to its name (names rule N1f)
		}
		void f_L12()
		{
			CMap const *pKept = &mp_Other;
			NMib::NStr::CStr Name;
			auto fG = [pKept, Name]() -> CMap const * { return pKept; };
			const_cast<CMap *>(fG())->f_Clear(); // W (a by-copy capture of another member, read from the closure's cell) [switch R3 section 10]
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: the const of a collection is cast away here, through a view the names rule can't follow to its name (names rule N1f)
		}
	};
}


// NG: a member stepped on a place of another class (a slot reinterpreted) is not the own local's; one of the local's
// class or of a base of it is.
namespace NG
{
	struct CApp : CPhaseActor
	{
		void f_G1()
		{
			COther Local;
			reinterpret_cast<CHolder *>(&Local)->m_Items.f_Clear(); // C (the storage is the function's own local whatever type it is read as; no object of an annotated holder exists there) [impl85 R3 section 3 and section 10 (a cast of the function's own storage to another pointer type is its own storage); W before, the coordinator decided]
		}
		void f_G2()
		{
			CHolder Local;
			Local.m_Items.f_Clear(); // C (the own local's member)
		}
		void f_G3()
		{
			CDerivedHolder Local;
			Local.m_Items.f_Clear(); // C (a member of a base of the local's class)
		}
	};
}
