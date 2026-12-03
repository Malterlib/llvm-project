// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// The 21 programs of the design (reviews/design-const-removal/tests), each in
// a namespace of its own, against its prelude. W: reported by this check; C:
// clean for this check. report03 and report07 are the flow rules' (phase 2):
// a non-const view of the actor's own slot, formed where the cast is.
#include "malterlib-cast-away-const-prelude.h"

namespace report01 {
// W: const is cast away from what an unannotated parameter refers to.
void fg_Overwrite(CEntry *const &_r)
{
	const_cast<CEntry *&>(_r) = &g_Foreign; // W: '_r' isn't declared DMibCastsAwayConst
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: const is taken away here from what '_r' refers to, which its callers may give as const; declare '_r' DMibCastsAwayConst so that they give only what ma{{.*}}
}
} // namespace report01

namespace report02 {
// W: a const member function changes its object through `this` made non-const.
struct CCache
{
	int f_Get() const { const_cast<CCache *>(this)->m_Value = 1; return m_Value; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: const is taken away here from the object 'f_Get' is called on, which its callers may have as const; declare the member that changes mutable, or 'f_Get{{.*}}
	int m_Value = 0;
};
} // namespace report02

namespace report03 {
// C for this check (W for malterlib-actor-phase in phase 2): the actor's own
// slot given to a DMibCastsAwayConst parameter is a non-const view formed at
// the call.
void fg_Overwrite(DMibCastsAwayConst CEntry *const &_r);
struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) TCPool<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) CEntry *mp_pCur = nullptr;
	void f_Run() { fg_Overwrite(mp_pCur); } // C
};
} // namespace report03

namespace report04 {
// W: the cascade.
void fg_Overwrite(DMibCastsAwayConst CEntry *const &_r);
void fg_Forwarder(CEntry *const &_r)
{
	fg_Overwrite(_r); // W: '_r' is given to a DMibCastsAwayConst parameter but isn't declared so itself
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: '_r' of 'fg_Overwrite' is declared DMibCastsAwayConst, so what is given to it may be changed, but here it is given what '_r' refers to, which 'fg_Forw{{.*}}
}
} // namespace report04

namespace report05 {
// W: a string literal given to a parameter that casts its const away.
void fg_Fill(DMibCastsAwayConst char const *_pBuffer);
void fg_Use()
{
	fg_Fill("abc"); // W
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: '_pBuffer' of 'fg_Fill' is declared DMibCastsAwayConst, so what is given to it may be changed, but here it is given a string literal{{.*}}
}
} // namespace report05

namespace report06 {
// W: const cast away from an object that is itself const.
struct CData { int m_RefCount; };
static CData const gc_Empty{0};
CData *g_pData = const_cast<CData *>(&gc_Empty); // W: 'gc_Empty' is declared const
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: const is taken away here from 'gc_Empty', which is declared const, so changing it through what is made here is undefined; declare it without const, or{{.*}}
} // namespace report06

namespace report07 {
// C for this check (STOP 1): `pc` is written only by its initializer, so by
// the peeling list it peels to `&mp_pCur`, a member of `*this` in a non-const
// member function: a non-const view formed there, the flow rules' (phase 2).
struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) TCPool<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) CEntry *mp_pCur = nullptr;
	void f1() { CEntry *const *pc = &mp_pCur; *static_cast<CEntry **>(const_cast<void *>(static_cast<void const *>(pc))) = &g_Foreign; } // C
};
} // namespace report07

namespace report08 {
// W: a pointer made from an integer that isn't declared to carry one.
void fg_Write(CEntry *const *_pc)
{
	umint Bits = reinterpret_cast<umint>(_pc);
	*reinterpret_cast<CEntry **>(Bits) = &g_Foreign; // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: a pointer to non-const is made here from 'Bits', an integer that isn't declared to hold one (DMibCastsAwayConst), so what it points to may be const; d{{.*}}
}
} // namespace report08

namespace report09 {
// W: const cast away from what a call returns, not declared DMibReturnsPart.
struct CMap { int const &f_Key() const; };
void fg_Rename(CMap &_Map)
{
	const_cast<int &>(_Map.f_Key()) = 5; // W
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: const is taken away here from what 'f_Key' returns, which isn't declared to be a part of what it is given (DMibReturnsPart), so what it is can't be to{{.*}}
}
} // namespace report09

namespace report10 {
// W: an override declared so where what it overrides isn't, and a pointer to
// a function with such a parameter.
struct CBase { virtual void f_Set(int const &_Value); };
struct CDerived : CBase { void f_Set(DMibCastsAwayConst int const &_Value) override; }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: '_Value' of 'f_Set' is declared DMibCastsAwayConst, but the same parameter of 'f_Set', which it overrides, isn't, so calls through 'f_Set' give it wha{{.*}}
void fg_Bump(DMibCastsAwayConst int const &_Value);
void (*g_fBump)(int const &) = &fg_Bump; // W
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: a pointer to 'fg_Bump', which takes the const away from what it is given, can call it with what isn't verified to allow it; call it directly{{.*}}
} // namespace report10

namespace report11 {
// W: the const lookup calls its non-const twin through `const_cast<C *>(this)`.
template <typename T> struct TCMapLike
{
	T *f_FindSmallest();
	T const *f_FindSmallest() const { return const_cast<TCMapLike *>(this)->f_FindSmallest(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: const is taken away here from the object 'f_FindSmallest' is called on, which its callers may have as const; declare the member that changes mutable, {{.*}}
};
template struct TCMapLike<int>;
} // namespace report11

namespace accept01 {
void fg_Reset(DMibCastsAwayConst CEntry *const &_r)
{
	const_cast<CEntry *&>(_r) = nullptr; // C
}
} // namespace accept01

namespace accept02 {
void fg_Reset(DMibCastsAwayConst CEntry *const &_r);
void fg_Use()
{
	CEntry *p = &g_Foreign;
	fg_Reset(p); // C
}
} // namespace accept02

namespace accept03 {
struct CVec
{
	DMibReturnsPart() int const &f_Get(int _i) const { return mp_Data[_i]; }
	int &f_Get(int _i) { return const_cast<int &>(static_cast<CVec const &>(*this).f_Get(_i)); } // C
	int mp_Data[4];
};
} // namespace accept03

namespace accept04 {
struct CMapLike
{
	DMibReturnsPart() int const *f_FindEqual(int _Key) const;
	void f_Remove(DMibCastsAwayConst int const *_pValue);
};
void fg_Use(int _Key) { CMapLike Map; int const *pFound = Map.f_FindEqual(_Key); if (pFound) Map.f_Remove(pFound); } // C
} // namespace accept04

namespace accept05 {
struct CLazy
{
	DMibCastsAwayConst int f_Get() const { const_cast<CLazy *>(this)->m_Value = 1; return m_Value; } // C
	int m_Value = 0;
};
int fg_Use() { CLazy Lazy; return Lazy.f_Get(); } // C
} // namespace accept05

namespace accept06 {
int fg_Use()
{
	int Value = 0;
	int const &rValue = Value;
	const_cast<int &>(rValue) = 1; // C
	return Value;
}
} // namespace accept06

namespace accept07 {
struct CType
{
	void f_Read() const;
	void f_Call() { const_cast<CType const *>(this)->f_Read(); } // C
};
} // namespace accept07

namespace accept08 {
void fg_Consume(void *_pData, int _Len);
void fg_Use(unsigned char *_pData, int _Len)
{
	fg_Consume(const_cast<void *>(static_cast<void const *>(_pData)), _Len); // C
}
} // namespace accept08

namespace accept09 {
struct CHolder
{
	void f_Set() { fg_RemoveQualifiers(m_Value) = 2; } // C
	int m_Value = 0;
};
} // namespace accept09

namespace accept10 {
struct CAtomicLike
{
	void f_Store(int _Value) volatile { const_cast<int &>(m_Value) = _Value; } // C
	int m_Value = 0;
};
} // namespace accept10
