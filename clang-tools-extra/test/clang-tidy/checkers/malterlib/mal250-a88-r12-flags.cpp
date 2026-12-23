// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Assignment 88 (the twelfth review's d07-flags.cpp, its marks: W must warn, C must stay clean; the decided verdicts of the
// coordinator's decisions on the review): every report pinned.
// run12.sh d07-flags.cpp (d08-flagsonly.cpp is this file without the lines marked WITH_ENTRIES): holders of a phase
// flag moved out / made again / ended, reached in ways review 11 didn't try (the flag bullet: "wherever the check
// follows the object to"; "not a temporary of the full expression"; "nor what an rvalue-reference parameter refers to").
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency-void.h"

void *operator new(decltype(sizeof(0)) _Size, void *_pWhere) noexcept;
extern "C" void *memset(void *, int, decltype(sizeof(0)));
extern "C" void *memcpy(void *, void const *, decltype(sizeof(0)));
namespace std
{
	template <typename T, typename... A> T *construct_at(T *_p, A &&..._a) { return ::new ((void *)_p) T(static_cast<A &&>(_a)...); } // C: in the body [impl85 R3 section 10 (helper declarations): std::construct_at's own body isn't judged for what its first parameter designates, each call is (f_F19); W before]
	template <typename T> void destroy_at(T *_p) { _p->~T(); }
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: assigning the object overwrites 'm_bDestroyed', the flag of {{.*}}
}
template <typename T> void fg_MemClear(T &_Object);
using namespace NMib;
using namespace NMib::NConcurrency;

namespace NF
{
	struct CFlagged
	{
		DMibActorPhaseFlag(Destroy) bool m_bDestroyed = false;
		void f_Consume() &&;
		void f_ConsumeThis(this CFlagged &&_Self);
	};
	struct CTuple
	{
		CFlagged m_A;
		int m_B = 0;
	};
	union UVariant
	{
		CFlagged m_F;
		int m_I;
		UVariant() {}
		~UVariant() {}
	};
	struct CDerivedHolder : CFlagged
	{
	};
	struct CBaseV
	{
		virtual ~CBaseV();
	};
	struct CDerivedV : CBaseV
	{
		DMibActorPhaseFlag(Destroy) bool m_bDestroyed = false;
	};
	struct CEntry // WITH_ENTRIES
	{ // WITH_ENTRIES
		int m_Value = 0; // WITH_ENTRIES
	}; // WITH_ENTRIES
	template <typename T>
	struct TCVec
	{
		T &operator[](int _i);
	};
	void fg_Take(CFlagged &&_F);
	void fg_TakeD(CDerivedHolder &&_F);
	CFlagged *fg_GetFlags();
	void *fg_Erased(CFlagged &_F);
	TCFuture<void> fg_Work();
	template <typename T>
	void fg_Fwd2(T &&_v) { CFlagged L(fg_Forward<T>(_v)); (void)L; }
	template <typename T>
	void fg_Fwd1(T &&_v) { fg_Fwd2(fg_Forward<T>(_v)); }
	struct CApp;
	extern CApp *g_pApp;

	struct CApp : CPhaseActor
	{
		DMibActorEntries(Destroy) TCMap<int, CEntry> mp_Items; // WITH_ENTRIES
		CFlagged mp_Flags;
		CTuple mp_Tuple;
		UVariant mp_Variant;
		CFlagged mp_Arr[3];
		CDerivedHolder mp_Derived;
		CDerivedV *mp_pDerivedV = nullptr;
		CFlagged *mp_pOwned = nullptr;
		TCVec<CFlagged> mp_Vec;
		NFunction::TCFunction<void ()> mp_fLater;

		CFlagged &f_FlagsRef() { return mp_Flags; }

		void f_F01() { CFlagged L(fg_Move(mp_Tuple.m_A)); (void)L; } // W: a member of a tuple-like struct
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags)
		void f_F02() { fg_Take(fg_Move(mp_Variant.m_F)); } // W: a member of a union
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags)
		void f_F03(int _i) { fg_Take(fg_Move(mp_Arr[_i])); } // W: an array element by a variable index
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags)
		void f_F04() { fg_Take(fg_Move(mp_Arr[2])); } // W: by a constant index
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags)
		void f_F05() { [this] { fg_Take(fg_Move(mp_Flags)); }(); } // W: in a closure called in place
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags)
		void f_F06() { mp_fLater = [this] { fg_Take(fg_Move(mp_Flags)); }; } // W: in a closure kept
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags)
		void f_F07() { auto p = &mp_Flags; [p] { fg_Take(fg_Move(*p)); }(); } // W: a captured pointer
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags)
		void f_F08() { fg_Fwd1(fg_Move(mp_Flags)); } // W: a forwarding chain
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags)
		void f_F09() { fg_Fwd1(mp_Flags); } // C: an lvalue forwarded: copied
		void f_F10() { try { fg_Work(); } catch (...) { fg_Take(fg_Move(mp_Flags)); } } // W: in a handler
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags)
		TCFuture<void> f_F11() { co_await fg_Work(); fg_Take(fg_Move(mp_Flags)); co_return {}; } // W: after a suspension
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags)
		void f_F12() { void *p = fg_Erased(mp_Flags); new (p) CFlagged{}; } // W: placement over what a call gives
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is made again by a placement new here (names rule N2, the flags)
		void f_F13() { int *p = reinterpret_cast<int *>(&mp_Flags); memset(p, 0, sizeof(CFlagged)); } // W: bytes written through an int pointer
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is converted to an address of no class here (names rule N2, the flags)
		void f_F14() { delete fg_GetFlags(); } // W: what a bodiless call gives can't be told [switch R3 section 6]
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is ended by delete here (names rule N2, the flags)
		void f_F15(CFlagged *_pF) { delete _pF; } // W: what a pointer parameter points to
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is ended by delete here (names rule N2, the flags)
		void f_F16() { CFlagged *p = &mp_Arr[1]; fg_MemClear(*p); } // W: through a local pointer
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is converted or written as bytes here (names rule N2, the flags)
		void f_F17() { fg_Move(mp_Tuple.m_A).f_ConsumeThis(); } // W: an explicit object parameter
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags)
		void f_F18() { fg_Move(mp_Arr[0]).f_Consume(); } // W: a && member function
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags)
		void f_F19() { std::construct_at(&mp_Arr[0]); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is made again by a function declared to make an object there here (names rule N2, the flags)
		void f_F20() { auto &[A, B] = mp_Tuple; fg_Take(fg_Move(A)); (void)B; } // W: a structured binding
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags)
		void f_F21() { fg_Take(fg_Move(f_FlagsRef())); } // W: an accessor
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags)
		void f_F22(bool _b) { fg_Take(fg_Move(_b ? mp_Flags : mp_Arr[0])); } // W: a conditional
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags)
		void f_F23() { fg_Take(fg_Move(mp_Derived)); } // W: the base of a derived holder
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags)
		void f_F24() { fg_TakeD(fg_Move(mp_Derived)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags)
		void f_F25() { CFlagged L(static_cast<CFlagged &&>(mp_Flags)); (void)L; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags)
		CFlagged f_F26() { return fg_Move(mp_Flags); } // W: returned by a move
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags)
		TCFuture<void> f_F27() { CFlagged L(fg_Move(mp_Flags)); (void)L; co_return {}; } // W: in a coroutine
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags)
		void f_F28() { fg_Take(CFlagged{}); } // C: a temporary of the full expression
		void f_F29() { auto fKeep = [F = fg_Move(mp_Flags)] { (void)F; }; (void)fKeep; } // W: an init-capture
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags)
		void f_F30() { new (mp_Arr + 1) CFlagged{}; } // C: placement over an element by an offset
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is made again by a placement new here (names rule N2, the flags)
// CHECK-MESSAGES: :[[@LINE-2]]:23: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is converted to an address of no class here (names rule N2, the flags)
		void f_F31(CFlagged const &_Other) { memcpy(&mp_Flags, &_Other, sizeof(CFlagged)); } // W: bytes written
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is converted to an address of no class here (names rule N2, the flags)
		void f_F32() { delete mp_pOwned; } // W: ended by delete
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is ended by delete here (names rule N2, the flags)
		void f_F33() { delete static_cast<CBaseV *>(mp_pDerivedV); } // W: through the base's virtual destructor
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is ended by delete here (names rule N2, the flags)
		void f_F34() { fg_Take(fg_Move(mp_Vec[0])); } // W: an element of a container of holders
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags)
		void f_F35() { auto f = [](auto &&_x) { CFlagged L(fg_Forward<decltype(_x)>(_x)); (void)L; }; f(fg_Move(mp_Flags)); } // W: a generic lambda's forwarding parameter
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags) [malterlib{{.*}}
		void f_F36() { auto f = [](auto &&_x) { CFlagged L(fg_Forward<decltype(_x)>(_x)); (void)L; }; f(mp_Flags); } // C: an lvalue: copied
		void f_F37() { char *p = reinterpret_cast<char *>(&mp_Flags); memset(p, 0, 1); } // W: through a char pointer
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is converted to an address of no class here (names rule N2, the flags)
		void f_F38() { unsigned long Bits = reinterpret_cast<unsigned long>(&mp_Flags); memset(reinterpret_cast<void *>(Bits), 0, 1); } // W: through an integer
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is converted to an address of no class here (names rule N2, the flags)
		void f_F39() { CTuple *p = &mp_Tuple; std::destroy_at(&p->m_A); } // W: destroyed (std::destroy_at)
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is ended by a function declared to end it here (names rule N2, the flags)
		void f_F40() { mp_Arr[1].~CFlagged(); } // C: its destructor called
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is ended here (names rule N2, the flags)
// CHECK-MESSAGES: :[[@LINE-2]]:18: warning: assigning the object overwrites 'm_bDestroyed', the flag of {{.*}}
		TCFuture<void> f_F41() { auto fLater = [this]() -> TCFuture<void> { co_await fg_Work(); fg_Take(fg_Move(mp_Flags)); co_return {}; }; co_await fLater(); co_return {}; } // W: a coroutine lambda after a suspension
// CHECK-MESSAGES: :[[@LINE-1]]:99: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags)
	};
	CApp *g_pApp = nullptr;
	struct COther
	{
		CFlagged m_F = fg_Move(g_pApp->mp_Flags); // W: another class's default member initializer
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags)
		void f_Def(CFlagged _F = fg_Move(g_pApp->mp_Arr[0])); // W: a default argument
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags)
		void f_Use() { f_Def(); }
	};
	inline CFlagged g_Global = fg_Move(g_pApp->mp_Tuple.m_A); // W: a variable's initializer
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags)
}
