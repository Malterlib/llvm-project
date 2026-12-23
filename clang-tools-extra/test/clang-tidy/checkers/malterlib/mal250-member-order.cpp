// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// The order of a class's members (DEFINITION-2 7.5.4): a view of a member put in a member of the same object that is declared
// before it, and so ends after it, is reported when that one's end reads what it holds (its destructor isn't trivial).
#include "malterlib-actor-phase.h"
struct CD { int m_V = 0; };
void fg_Use(CD const *_p);
struct CEnd { CD const *m_p = nullptr; ~CEnd() { fg_Use(m_p); } };
struct CFn { CFn(); template <typename tf_F> CFn(DMibKeepsArgument tf_F &&_f) : m_p(new auto(_f)) {} CFn &operator = (CFn &&); ~CFn(); void *m_p; };
struct CDefault { CEnd m_End{&m_D}; CD m_D; CDefault() {} }; // W default member initializer
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'm_D' ends before 'm_End' when their object is destroyed
struct CAggregate { CEnd m_End{&m_D}; CD m_D; }; void a() { CAggregate A{}; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'm_D' ends before 'm_End' when their object is destroyed
struct CMemInit { CEnd m_End; CD m_D; CMemInit() : m_End{&m_D} {} }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'm_D' ends before 'm_End' when their object is destroyed
struct CMemInit2 { CD m_D; CEnd m_End; CMemInit2() : m_End{&m_D} {} }; // C
struct CBase { CEnd m_End; }; struct CDerived : CBase { CD m_D; void f() { m_End.m_p = &m_D; } }; // W a base's member
// CHECK-MESSAGES: :[[@LINE-1]]:88: warning: 'm_D' ends before 'm_End' when their object is destroyed
struct CBase2 { CD m_D; }; struct CDerived2 : CBase2 { CEnd m_End; void f() { m_End.m_p = &m_D; } }; // C
struct CThis { CFn m_f; CD m_D; void f() { m_f = [this] { (void)m_D; }; } }; // C a view of the whole
struct CThrough { CEnd m_End; CD *m_pD; void f() { m_End.m_p = m_pD; } }; // C what a raw pointer points to
struct CLocal { CFn m_f; CD m_D; void f() { CFn f([&r = m_D] { (void)r; }); m_f = static_cast<CFn &&>(f); } }; // W moved from a local holder
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: 'm_D' ends before 'm_f' when their object is destroyed
struct CVia { CEnd m_End; CD m_D; void f() { CD const *p = &m_D; m_End.m_p = p; } }; // W through a local pointer
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: 'm_D' ends before 'm_End' when their object is destroyed
struct CPart { CEnd m_End; CD m_A[2]; void f(int i) { m_End.m_p = &m_A[i]; } }; // W a part of the later member
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: 'm_A' ends before 'm_End' when their object is destroyed
struct CDeep { struct CIn { CEnd m_End; } m_In; CD m_D; void f() { m_In.m_End.m_p = &m_D; } }; // W a member of an earlier member
// CHECK-MESSAGES: :[[@LINE-1]]:85: warning: 'm_D' ends before 'm_In' when their object is destroyed
struct COther { CEnd m_End; CD m_D; void f(COther &_o) { m_End.m_p = &_o.m_D; } }; // C (another object: no order)
void b(CMemInit *_p) { _p->m_End.m_p = &_p->m_D; } // W the same object through a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'm_D' ends before 'm_End' when their object is destroyed
void c(CMemInit &_r) { _r.m_End.m_p = &_r.m_D; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'm_D' ends before 'm_End' when their object is destroyed
struct CNum { CEnd m_End; CD m_D; int m_n; void f() { m_n = m_D.m_V; } }; // C a number
struct CInPlace { CEnd m_End; CD m_D; void f() { [&] { m_End.m_p = &m_D; }(); } }; // W in a closure in place
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: 'm_D' ends before 'm_End' when their object is destroyed
struct CPlain { CD const *m_p = nullptr; };
namespace NOwned
{
	template <typename t_CType> struct TCUniquePointer
	{
		TCUniquePointer(); TCUniquePointer(TCUniquePointer &&_Other) noexcept; ~TCUniquePointer(); TCUniquePointer &operator = (TCUniquePointer &&_Other) noexcept;
		DMibReturnsPart() t_CType *f_Get() const noexcept; DMibReturnsPart() t_CType *operator -> () const noexcept;
		DMibOwnedPart t_CType *m_pObject;
	};
}
struct CO1 { NOwned::TCUniquePointer<CEnd> m_pV; CD m_D; void f() { m_pV->m_p = &m_D; } }; // W the owned object's end reads it
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: 'm_D' ends before 'm_pV' when their object is destroyed
struct CO2 { NOwned::TCUniquePointer<CPlain> m_pV; CD m_D; void f() { m_pV->m_p = &m_D; } }; // C trivially destroyed
struct CO3 { CEnd m_End; NOwned::TCUniquePointer<CD> m_pD; void f() { m_End.m_p = m_pD.f_Get(); } }; // W what a later owner owns ends with it
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: 'm_pD' ends before 'm_End' when their object is destroyed
struct CO4 { NOwned::TCUniquePointer<CD> m_pD; CEnd m_End; void f() { m_End.m_p = m_pD.f_Get(); } }; // C
struct CList { CList(); ~CList(); void f_Add(DMibKeepsArgument CD const &_r); CD const **m_pp; };
template <typename t_C> struct TCT { CList m_L; t_C m_D; void f() { m_L.f_Add(m_D); } }; template struct TCT<CD>; // W in a template
// CHECK-MESSAGES: :[[@LINE-1]]:79: warning: 'm_D' ends before 'm_L' when their object is destroyed
struct CE { CEnd m_End; CD m_D; }; struct CArr { CE m_A[4]; void f(int i) { m_A[i].m_End.m_p = &m_A[i].m_D; } }; // W the members of one element
// CHECK-MESSAGES: :[[@LINE-1]]:96: warning: 'm_D' ends before 'm_End' when their object is destroyed
struct CArr2 { CEnd m_E[2]; CD m_D; void f(int i) { m_E[i].m_p = &m_D; } }; // W an array of holders
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: 'm_D' ends before 'm_E' when their object is destroyed
struct CN { CEnd m_End; struct { CD m_D; }; void f() { m_End.m_p = &m_D; } }; // W a member of an anonymous struct
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: 'm_D' ends before 'm_End' when their object is destroyed
struct CErased { CErased(); template <typename tf_F> CErased(DMibKeepsArgument tf_F &&_f); CErased(CErased &&); CErased &operator = (CErased &&); ~CErased(); unsigned char m_S[32]; };
struct CEr { CErased m_f; CD m_D; void f() { m_f = [&r = m_D] { (void)r; }; } }; // W type-erased
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'm_D' ends before 'm_f' when their object is destroyed
struct CPtr { CErased m_f; CD m_D; void f() { m_f = [p = &m_D] { (void)p; }; } }; // W captured pointer
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'm_D' ends before 'm_f' when their object is destroyed
struct CCond { CEnd m_End; CD m_D; CD const *m_pO; void f(bool b) { m_End.m_p = b ? &m_D : m_pO; } }; // W one arm
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: 'm_D' ends before 'm_End' when their object is destroyed
struct CB1 { CEnd m_End; }; struct CB2 { CD m_D; }; struct CDB : CB1, CB2 { void f() { m_End.m_p = &m_D; } }; // C (limit: the order of two bases)
struct CLamb { CErased m_f; CEnd m_End; CD m_D; void f() { m_f = [this] { m_End.m_p = &m_D; }; } }; // W in the body of a closure that leaves
// CHECK-MESSAGES: :[[@LINE-1]]:87: warning: 'm_D' ends before 'm_End' when their object is destroyed
// What the end READS decides (R81), not whether the destructor is trivial.
struct CTxt { CTxt(); CTxt(CTxt const &); CTxt &operator = (CTxt const &); ~CTxt(); char *m_s; };
template <typename t_C> struct TCVec { TCVec(); ~TCVec(); void f_Remove(int _i); void f_Add(DMibKeepsArgument t_C const &_v); DMibOwnedPart t_C *mp_p; };
struct CItem { CTxt m_Name; CD *m_pTarget = nullptr; };
struct CParser { CTxt m_Buffer; char const *m_pAt = nullptr; };
struct CDefaulted { CTxt m_Name; CD *m_p = nullptr; ~CDefaulted() = default; };
struct CWritten { ~CWritten(); CWritten *m_pParent = nullptr; };
struct R01 { CItem m_Current; CD m_D; void f() { m_Current.m_pTarget = &m_D; } }; // C a name and a raw pointer
struct R02 { CParser m_P; char m_Text[16]; void f() { m_P.m_pAt = m_Text; } }; // C a parser before its text
struct R03 { TCVec<CD *> m_List; CD m_D; void f() { m_List.f_Add(&m_D); } }; // C a container of raw pointers
struct R04 { CWritten m_Child; CWritten m_Root; R04() { m_Child.m_pParent = &m_Root; } }; // W a written destructor, whatever it reads
// CHECK-MESSAGES: :[[@LINE-1]]:77: warning: 'm_Root' ends before 'm_Child' when their object is destroyed
struct R05 { CDefaulted m_s; CD m_D; void f() { m_s.m_p = &m_D; } }; // C a defaulted one
struct R06 { TCVec<CEnd> m_List; CD m_D; void f() { CEnd E; E.m_p = &m_D; m_List.mp_p->m_p = &m_D; } }; // W a container of guards
// CHECK-MESSAGES: :[[@LINE-1]]:94: warning: 'm_D' ends before 'm_List' when their object is destroyed
struct R07 { NOwned::TCUniquePointer<CItem> m_pItem; CD m_D; void f() { m_pItem->m_pTarget = &m_D; } }; // C an owner of such an item
struct R10 { CItem m_a[2]; CD m_D; void f(int i) { m_a[i].m_pTarget = &m_D; } }; // C an array of such items
struct R11 { struct CIn { CTxt m_Name; CEnd m_End; } m_In; CD m_D; void f() { m_In.m_End.m_p = &m_D; } }; // W the member that holds it writes one
// CHECK-MESSAGES: :[[@LINE-1]]:96: warning: 'm_D' ends before 'm_In' when their object is destroyed
struct CKeepsFn { CKeepsFn(); template <typename tf_F> CKeepsFn(DMibKeepsArgument tf_F &&_f); void *m_p; };
struct R12 { CKeepsFn m_f; CD m_D; R12() : m_f([&r = m_D] { (void)r; }) {} }; // W keeps a callable by its declaration
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'm_D' ends before 'm_f' when their object is destroyed
// A base that writes the destructor, and a guard's template, which is no collection.
struct CBaseW { ~CBaseW(); CD *m_pB; };
struct CDerW : CBaseW { int m_i; };
struct CPtr2 { char *m_pBuf; };
template <typename t_C> struct TCGuard { ~TCGuard(); t_C *m_p; };
template <typename t_C> struct DMibEntryContainer(t_C) TCDeclared { ~TCDeclared(); void f_Add(DMibKeepsArgument t_C const &_v); t_C *m_p; };
struct R20 { CDerW m_h; CD m_D; void f() { m_h.m_pB = &m_D; } }; // W a base of the holder writes it
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'm_D' ends before 'm_h' when their object is destroyed
struct R21 : CBaseW { CD m_D; void f() { m_pB = &m_D; } }; // W a base of the object writes it
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'm_D' ends before 'm_pB' when their object is destroyed
struct R22 { TCGuard<CPtr2> m_h; CPtr2 m_D; void f() { m_h.m_p = &m_D; } }; // W a guard over a class that refers to something
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: 'm_D' ends before 'm_h' when their object is destroyed
struct R23 { TCDeclared<CD *> m_h; CD m_D; void f() { m_h.f_Add(&m_D); } }; // C a container by its declaration, of raw pointers
struct R24 { TCDeclared<CEnd *> m_h; TCDeclared<CEnd> m_g; CEnd m_D; void f() { m_h.f_Add(&m_D); } }; // C
