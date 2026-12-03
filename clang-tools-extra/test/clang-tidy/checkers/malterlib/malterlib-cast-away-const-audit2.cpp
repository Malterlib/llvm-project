// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// The causes the second audit found, and the decisions on them: a pointer
// to an annotated data member, an integer reference declared so, the binder
// forms of an actor call, a bit cast that adds const below a level, tags made
// exact, 3c made exact, and the integer walk through a materialized temporary
// and a statement expression.
#include "malterlib-cast-away-const.h"

using namespace NMib::NConcurrency;

// Fix 1: a pointer to an annotated data member is a view of it without
// const, reported where it is formed, also as a template argument.
struct CM
{
	DMibCastsAwayConst umint m_Bits = 0;
	DMibCastsAwayConst CEntry const *m_p = nullptr;
	umint m_Plain = 0;
	void f_Through(umint CM::*_pMember) { this->*_pMember = (umint)&gc_Entry; } // C a store through a member pointer: judged where the pointer is formed
	void f_Formed() { this->*(&CM::m_Bits) = (umint)&gc_Entry; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'm_Bits' is declared DMibCastsAwayConst, so what is stored in it is judged where it is stored, but a view of it without const is made here, through wh{{.*}}
};
// The template's use of its parameter is no formation: judged at the argument.
template <umint CM::*t_pMember>
void fg_SetVia(CM &_o) { _o.*t_pMember = (umint)&gc_Entry; } // C
template <CEntry const *CM::*t_pMember>
void fg_SetViaP(CM &_o) { _o.*t_pMember = &gc_Entry; } // C
template <umint CM::*t_pMember>
struct THolder
{
};
template <umint CM::*t_pMember = &CM::m_Bits> // W the default argument forms it
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'm_Bits' is declared DMibCastsAwayConst, so what is stored in it is judged where it is stored, but a view of it without const is made here, through wh{{.*}}
void fg_Default() {}
void fg_MemberPointers(CM &_o)
{
	umint CM::*pm = &CM::m_Bits; // W
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'm_Bits' is declared DMibCastsAwayConst, so what is stored in it is judged where it is stored, but a view of it without const is made here, through wh{{.*}}
	_o.*pm = (umint)&gc_Entry;
	auto pp = &CM::m_p; // W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'm_p' is declared DMibCastsAwayConst, so what is stored in it is judged where it is stored, but a view of it without const is made here, through which{{.*}}
	(_o.*pp) = &gc_Entry;
	fg_SetVia<&CM::m_Bits>(_o); // W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'm_Bits' is declared DMibCastsAwayConst, so what is stored in it is judged where it is stored, but a view of it without const is made here, through wh{{.*}}
	fg_SetViaP<&CM::m_p>(_o); // W
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'm_p' is declared DMibCastsAwayConst, so what is stored in it is judged where it is stored, but a view of it without const is made here, through which{{.*}}
	_o.f_Through(&CM::m_Bits); // W
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'm_Bits' is declared DMibCastsAwayConst, so what is stored in it is judged where it is stored, but a view of it without const is made here, through wh{{.*}}
	THolder<&CM::m_Bits> Holder; // W
// CHECK-MESSAGES: :[[@LINE-1]]:11: warning: 'm_Bits' is declared DMibCastsAwayConst, so what is stored in it is judged where it is stored, but a view of it without const is made here, through wh{{.*}}
	(void)Holder;
	fg_Default();
	umint const CM::*pConst = &CM::m_Bits; // C made const again: nothing is stored through it
	(void)pConst;
	if (&CM::m_Bits == nullptr) // C compared
		return;
	(void)&CM::m_p; // C discarded
	(void)sizeof(&CM::m_Bits); // C unevaluated
	umint CM::*pPlain = &CM::m_Plain; // C not annotated
	(void)pPlain;
}

// A structured binding of a declared member: a view without const, unless
// the binding is const.
void fg_Bindings(CM &_o)
{
	auto &[Bits, p, Plain] = _o; // W
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'm_Bits' is declared DMibCastsAwayConst, so what is stored in it is judged where it is stored, but a view of it without const is made here, through wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:15: warning: 'm_p' is declared DMibCastsAwayConst, so what is stored in it is judged where it is stored, but a view of it without const is made here, through which{{.*}}
	(void)Bits;
	auto const &[ConstBits, pConst, ConstPlain] = _o; // C
	(void)ConstBits;
	auto const [CopyBits, pCopy, CopyPlain] = _o; // C a const copy
	(void)CopyBits;
}

// Fix 2: an integer reference declared so is a misuse; an integer that holds
// a pointer is declared so itself. A reference to a pointer is as before.
struct CR1
{
	DMibCastsAwayConst umint &m_rBits; // W
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'm_rBits' is declared DMibCastsAwayConst, but it is a reference to an integer that isn't const, which has no const to take away, and an integer that h{{.*}}
};
void fg_R1(umint &_r)
{
	CR1 x{_r};
	*(CEntry *)x.m_rBits = CEntry(); // W not credited: an integer that isn't declared so
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: a pointer to non-const is made here from 'm_rBits', an integer that isn't declared to hold one (DMibCastsAwayConst), so what it points to may be const{{.*}}
}
void fg_R3(DMibCastsAwayConst umint &_rBits) // W
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: '_rBits' is declared DMibCastsAwayConst, but it is a reference to an integer that isn't const, which has no const to take away, and an integer that ho{{.*}}
{
	_rBits = (umint)&gc_Entry;
}
void fg_R4(umint &_rPlain)
{
	DMibCastsAwayConst umint &rLocal = _rPlain; // W
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'rLocal' is declared DMibCastsAwayConst, but it is a reference to an integer that isn't const, which has no const to take away, and an integer that ho{{.*}}
	*(CEntry *)rLocal = CEntry(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: a pointer to non-const is made here from 'rLocal', an integer that isn't declared to hold one (DMibCastsAwayConst), so what it points to may be const;{{.*}}
}
// A reference to a const integer declared so: about what it refers to; what
// is made from the integer isn't from an integer declared so.
void fg_R6(DMibCastsAwayConst umint const &_rBits)
{
	const_cast<umint &>(_rBits) = 0; // C its referent's const
	*(CEntry *)_rBits = CEntry(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: a pointer to non-const is made here from '_rBits', an integer that isn't declared to hold one (DMibCastsAwayConst), so what it points to may be const;{{.*}}
}
struct CR2
{
	DMibCastsAwayConst CEntry const *&m_rp;
};
void fg_R2(CEntry const *&_rp)
{
	CR2 x{_rp}; // W the initializer: what _rp refers to may be const
// CHECK-MESSAGES: :[[@LINE-1]]:8: warning: const is taken away here from what '_rp' refers to, which its callers may give as const; declare '_rp' DMibCastsAwayConst so that they give only what {{.*}}
	*const_cast<CEntry *>(x.m_rp) = CEntry(); // C
}
void fg_R2b(CR2 &_x) { _x.m_rp = &gc_Entry; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: const is taken away here from 'gc_Entry', which is declared const, so changing it through what is made here is undefined; declare it without const, or{{.*}}

// Fix 3: the binder forms of an actor call are calls, their arguments judged
// as at a direct call; Malterlib7's shapes.
#define DTestLogOrDiscard(d_Call, d_Message) (d_Call).f_DiscardResult()
struct CActorD : CActor
{
	TCFuture<int> f_Take(DMibCastsAwayConst int const *_p);
	TCFuture<int> f_Second(int _Value, DMibCastsAwayConst int const *_p);
	TCFuture<int> fp_Drain(DMibCastsAwayConst int const *_p);
	template <typename tf_CReturn>
	TCFuture<int> f_DispatchWithReturn(DMibCastsAwayConst int const *_p);
	TCFuture<int> f_Self(int const *_pC)
	{
		int Local = 0;
		DTestLogOrDiscard(fg_ThisActor(this).f_Bind<&CActorD::fp_Drain>(&Local), "Draining"); // C
		DTestLogOrDiscard(fg_ThisActor(this).f_Bind<&CActorD::fp_Drain>(_pC), "Draining"); // W
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: '_p' of 'fp_Drain' is declared DMibCastsAwayConst, so what is given to it may be changed, but here it is given what can't be told to allow it: give wh{{.*}}
		co_return 0;
	}
};
TCFuture<int> fg_Binders(TCActor<CActorD> _Actor, int const *_pC)
{
	int Local = 0;
	co_await _Actor.f_Bind<&CActorD::f_Take>(&Local); // C
	co_await _Actor.f_Bind<&CActorD::f_Take>(_pC); // W
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: '_p' of 'f_Take' is declared DMibCastsAwayConst, so what is given to it may be changed, but here it is given what can't be told to allow it: give what{{.*}}
	_Actor.f_Bind<&CActorD::f_Second>(5, &Local).f_DiscardResult(); // C
	_Actor.f_Bind<&CActorD::f_Second>(5, &gc_Int).f_DiscardResult(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: '_p' of 'f_Second' is declared DMibCastsAwayConst, so what is given to it may be changed, but here it is given 'gc_Int', which is declared const{{.*}}
	co_await _Actor.f_Bind<&CActorD::f_Take, 1>(&Local); // C
	co_await _Actor.f_Bind<&CActorD::f_DispatchWithReturn<TCFuture<void>>>(&Local); // C
	co_await _Actor.f_BindByValue<&CActorD::f_Take>(&Local); // C
	auto Bound = fg_Move(_Actor).f_Bind<&CActorD::f_Take>(&Local); // C
	co_await fg_Move(Bound);
	auto pFunction = &CActorD::f_Take; // W not a call
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: a pointer to 'f_Take', which takes the const away from what it is given, can call it with what isn't verified to allow it; call it directly{{.*}}
	(void)pFunction;
	co_return 0;
}
// A function's template parameter used in the body: formed at the argument.
template <auto tf_pFunction>
void fg_UseFunction()
{
	auto pFunction = tf_pFunction; // C
	(void)pFunction;
}
void fg_GivesFunction()
{
	fg_UseFunction<&CActorD::f_Take>(); // W not an actor call
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: a pointer to 'f_Take', which takes the const away from what it is given, can call it with what isn't verified to allow it; call it directly{{.*}}
}

// Fix 4: a bit cast that adds const below a level without it.
void fg_BitCasts(CEntry **_pp)
{
	*std::bit_cast<CEntry const **>(_pp) = &gc_Entry; // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is added here below a level that isn't const, through which a pointer to const can be stored where a pointer to non-const is read back; make the{{.*}}
	*__builtin_bit_cast(CEntry const **, _pp) = &gc_Entry; // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is added here below a level that isn't const, through which a pointer to const can be stored where a pointer to non-const is read back; make the{{.*}}
	CEntry const *pLoaded = *std::bit_cast<CEntry const **>(_pp); // C loaded
	(void)pLoaded;
	CEntry const *const *pSafe = std::bit_cast<CEntry const *const *>(_pp); // C every level above const
	(void)pSafe;
}

// Fix 5: a tag made from a pointer is allowed only beside exactly one whole
// pointer operand.
void fg_Tags(int const *_pC, int *_pN, umint _Bits, int _FD)
{
	*(int *)(((umint)_pC & 0xFFF) | ((((umint)_pC >> 12) & 0xFFF) << 12) | ((((umint)_pC >> 24) & 0xFFF) << 24)) = 1; // W pieces of a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: a pointer to non-const is made here from an integer made from more than one pointer, so what it points to can't be told; make it from one pointer, or {{.*}}
	*(int *)((((umint)_pN >> 12) & 0xFFF) << 12) = 1; // C a mask moved by a shift isn't a tag: the piece is the one pointer operand, judged by _pN (after the third audit)
	*(int *)(((umint)_pC & 1) | (umint)_pN) = 1; // C the tag-merge idiom: judged by _pN
	*(int *)(((umint)_pN & 1) | (umint)_pC) = 1; // W judged by _pC
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from what '_pC' points to, which its callers may give as const; declare '_pC' DMibCastsAwayConst so that they give only what {{.*}}
	*(int *)((_Bits & 1) | 2) = 1; // W a tag of an integer that may hold a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: a pointer to non-const is made here from an integer, an integer that isn't declared to hold one (DMibCastsAwayConst), so what it points to may be cons{{.*}}
	*(int *)(((umint)_FD & 1) | 2) = 1; // C a tag of a narrower integer holds no pointer
	*(int *)((_Bits & 1) | (umint)_pN) = 1; // C beside one whole pointer
}
struct CD
{
	DMibCastsAwayConst umint m_Bits = 0;
	void f_Store(int const *_pC)
	{
		m_Bits = ((umint)_pC & 0xFFF) | ((((umint)_pC >> 12) & 0xFFF) << 12); // W
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: const is taken away here from what '_pC' points to, which its callers may give as const; declare '_pC' DMibCastsAwayConst so that they give only what {{.*}}
		m_Bits |= ((umint)_pC & 1); // C a tag beside the declared integer
		*(int *)((m_Bits & 1) | 2) = 1; // W a tag of the declared integer alone
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: a pointer to non-const is made here from an integer, an integer that isn't declared to hold one (DMibCastsAwayConst), so what it points to may be cons{{.*}}
	}
};

// Fix 6: within a function the walk goes through a narrowing conversion to
// its root; only a narrower integer the function didn't make from a pointer
// is accepted.
void fg_TakeSmall(unsigned *_pSmall);
struct CSmall
{
	unsigned m_Id = 0;
};
void fg_Narrow(int const *_pC, int *_pN, CSmall &_Small)
{
	*(int *)(umint)(unsigned)(umint)_pC = 1; // W truncated and widened back
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from what '_pC' points to, which its callers may give as const; declare '_pC' DMibCastsAwayConst so that they give only what {{.*}}
	*(int *)(umint)(unsigned)(umint)_pN = 1; // C judged by _pN
	unsigned Small = (unsigned)(umint)_pC;
	*(int *)(umint)Small = 1; // W made from _pC in this function
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: a pointer to non-const is made here from 'Small', an integer that isn't declared to hold one (DMibCastsAwayConst), so what it points to may be const; {{.*}}
	unsigned Own = (unsigned)(umint)_pN;
	*(int *)(umint)Own = 1; // W this function makes narrow integers from pointers: of unknown origin (3c without store tracking, after the third audit)
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: a pointer to non-const is made here from 'Own', an integer that isn't declared to hold one (DMibCastsAwayConst), so what it points to may be const; de{{.*}}
	unsigned Given = 5;
	fg_TakeSmall(&Given);
	*(int *)(umint)Given = 1; // W of unknown origin, as every narrow integer of this function
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: a pointer to non-const is made here from 'Given', an integer that isn't declared to hold one (DMibCastsAwayConst), so what it points to may be const; {{.*}}
	unsigned Viewed = 5;
	unsigned &rViewed = Viewed;
	rViewed = 7;
	*(int *)(umint)Viewed = 1; // W a view of it made here: can't be told
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: a pointer to non-const is made here from 'Viewed', an integer that isn't declared to hold one (DMibCastsAwayConst), so what it points to may be const;{{.*}}
	_Small.m_Id = (unsigned)(umint)_pC;
	*(int *)(umint)_Small.m_Id = 1; // W stored from _pC in this function
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: a pointer to non-const is made here from 'm_Id', an integer that isn't declared to hold one (DMibCastsAwayConst), so what it points to may be const; d{{.*}}
	*(int *)((umint)(unsigned)(umint)_pN + 4) = 1; // C the truncated pointer is _pN
}

// Fix 7: through a materialized temporary and a statement expression.
void fg_Temporaries(int *_pN, int const *_pC)
{
	*__builtin_bit_cast(int *, (umint)_pN) = 1; // C
	*std::bit_cast<int *>((umint)_pN) = 1; // C
	*(int *)({ (umint)_pN; }) = 1; // C
	*std::bit_cast<int *>((umint)_pC) = 1; // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from what '_pC' points to, which its callers may give as const; declare '_pC' DMibCastsAwayConst so that they give only what {{.*}}
	*(int *)({ (umint)_pC; }) = 1; // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from what '_pC' points to, which its callers may give as const; declare '_pC' DMibCastsAwayConst so that they give only what {{.*}}
	umint const Bits = (umint)_pN;
	*std::bit_cast<int *>(Bits) = 1; // W an integer local isn't followed
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: a pointer to non-const is made here from 'Bits', an integer that isn't declared to hold one (DMibCastsAwayConst), so what it points to may be const; d{{.*}}
}

// A function template's specialization (or an overload) named as a template
// argument is written as an unresolved lookup: judged where the
// specialization resolves it, reported at the written location, once.
template <typename tf_C>
void fg_FreeT(DMibCastsAwayConst tf_C const *_p);
template <typename tf_C>
void fg_PlainT(tf_C const *_p);
void fg_Overloaded(DMibCastsAwayConst int const *_p);
void fg_Overloaded(long _Value);
struct CTemplates
{
	template <typename tf_C>
	void f_T(DMibCastsAwayConst tf_C const *_p);
	template <typename tf_C>
	DMibCastsAwayConst void f_ConstT() const;
};
template <auto tf_p>
void fg_UseNamed() {}
template <auto tf_p>
struct TCUseFunction
{
};
template <auto tf_p>
inline constexpr bool gc_UseFunction = true;
template <auto tf_p = &fg_FreeT<int>> // W
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: a pointer to 'fg_FreeT', which takes the const away from what it is given, can call it with what isn't verified to allow it; call it directly{{.*}}
void fg_DefaultUsed() {}
template <auto tf_p = &fg_FreeT<short>> // C never used: nothing resolves it
void fg_DefaultUnused() {}
template <typename tf_C>
void fg_InTemplate()
{
	fg_UseNamed<&CTemplates::f_T<tf_C>>(); // W each instantiation resolves it: once
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: a pointer to 'f_T', which takes the const away from what it is given, can call it with what isn't verified to allow it; call it directly{{.*}}
	fg_UseNamed<&fg_FreeT<int>>(); // W once, for both instantiations
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: a pointer to 'fg_FreeT', which takes the const away from what it is given, can call it with what isn't verified to allow it; call it directly{{.*}}
}
void fg_Specializations()
{
	fg_UseNamed<&fg_FreeT<int>>(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: a pointer to 'fg_FreeT', which takes the const away from what it is given, can call it with what isn't verified to allow it; call it directly{{.*}}
	fg_UseNamed<&CTemplates::f_T<int>>(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: a pointer to 'f_T', which takes the const away from what it is given, can call it with what isn't verified to allow it; call it directly{{.*}}
	fg_UseNamed<&CTemplates::f_ConstT<int>>(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: a pointer to 'f_ConstT', which takes the const away from what it is given, can call it with what isn't verified to allow it; call it directly{{.*}}
	fg_UseNamed<&fg_PlainT<int>>(); // C not annotated
	fg_UseNamed<static_cast<void (*)(int const *)>(&fg_Overloaded)>(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: a pointer to 'fg_Overloaded', which takes the const away from what it is given, can call it with what isn't verified to allow it; call it directly{{.*}}
	TCUseFunction<&fg_FreeT<long>> Holder; // W
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: a pointer to 'fg_FreeT', which takes the const away from what it is given, can call it with what isn't verified to allow it; call it directly{{.*}}
	(void)Holder;
	(void)gc_UseFunction<&CTemplates::f_T<long>>; // W
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: a pointer to 'f_T', which takes the const away from what it is given, can call it with what isn't verified to allow it; call it directly{{.*}}
	fg_DefaultUsed();
	fg_InTemplate<int>();
	fg_InTemplate<long>();
}
