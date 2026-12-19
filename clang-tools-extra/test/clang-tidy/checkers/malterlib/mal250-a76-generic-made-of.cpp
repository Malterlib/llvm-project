// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Assignment 76, F2 of the real-code edit audit (the rows' reports inside the framework's future / promise templates for
// a holder behind a shared owner returned by coroutines): generic code is exempt by how the holder entered it, through
// a parameter or its object whose type depends on the template's parameters, "made of the holder's class". Made of, at
// any depth: by the type's template arguments (`TCStorage<TCSharedPointer<CH>>`, a result's storage), and of a closure
// written in an instantiation of a template, by what it captures (not its `this`: the object of the code it is written
// in, judged as that code). Its body is not judged; the user's call is (here `co_return`-like hand-outs at the user's
// line are the decided reports: returning a shared owner of a holder is a hand-out). W: reported; C: not.

#include "malterlib-actor-phase.h"

struct CH { DMibActorEntries(Destroy) TCMap<int, int> m_Items; };

namespace NA76
{
	template <typename t_CType>
	struct TCStorage
	{
		alignas(t_CType) unsigned char m_Data[sizeof(t_CType)];
		t_CType &f_Get() { return *reinterpret_cast<t_CType *>(m_Data); }
		void f_Destruct() { f_Get().~t_CType(); } // W [switch R3 section 6 / D7]
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is ended here without the authority of those phases on its own object (names rule N2)
	};
	void fg_Unknown(void *_pData);
	template <typename t_CType>
	struct TCResult
	{
		TCStorage<t_CType> m_Storage;
		void (*m_pfOnResult)(t_CType &&) = nullptr;
		~TCResult() { m_Storage.f_Destruct(); } // C: generic in CH (its storage made of a shared owner of it)
		void f_Report() { m_pfOnResult(static_cast<t_CType &&>(m_Storage.f_Get())); } // C: generic code given it to code not known (reported here before)
		void f_Later()
		{
			auto fLater = [pStorage = &m_Storage]() { fg_Unknown(&pStorage->f_Get()); }; // C: a closure of a template made of what it captures
			fLater();
		}
	};
	template struct TCResult<NMib::NStorage::TCSharedPointer<CH>>;
}

struct CApp : CActor
{
	NMib::NStorage::TCSharedPointer<CH> mp_pHolder;
	void f_Give(NA76::TCResult<NMib::NStorage::TCSharedPointer<CH>> &_Result)
	{
		_Result.f_Report(); // C: the user's call of the generic code given the holder (judged at the call; the body isn't) [switch R1: a holder handed on keeps its annotation]
	}
	void f_Unknown()
	{
		NA76::fg_Unknown(&mp_pHolder->m_Items); // W: the user's own code, a holder's collection given changeable to a declared function
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'm_Items' is declared to lose entries only in Destroy, but it is converted here (BitCast) (names rule N1f)
	}
};
