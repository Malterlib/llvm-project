// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// Whose end is asked (7.5.4a, R287): of the classes on a way to a place that can hold what was put in a member, not of what is beside it.
#include "malterlib-actor-phase.h"
using NMib::NContainer::TCMap; using NMib::NContainer::TCVector;
struct CSt { CSt(); CSt(CSt const &); CSt &operator = (CSt const &); ~CSt(); char *m_p; };
struct CObj { int m_n = 0; void f_Do(); }; struct CItem { CObj *m_pO = nullptr; int m_n = 0; }; struct CEnd { CObj const *m_p = nullptr; ~CEnd(); };
template <typename t_C> struct TCOwn { TCOwn(); TCOwn(TCOwn &&) noexcept; ~TCOwn(); DMibReturnsPart() t_C *operator -> () const noexcept; DMibReturnsPart() t_C &operator * () const noexcept; DMibOwnedPart t_C *m_pObject; };
template <typename t_C> struct DMibEntryContainer(t_C) TCDec { ~TCDec(); void f_Add(DMibKeepsArgument t_C const &_v); DMibReturnsPart() t_C &f_Get(); t_C *m_p; };
struct A1 { TCVector<TCMap<CSt, CItem>> m_V; CObj m_O; void f(CSt const &_k) { m_V[0][_k].m_pO = &m_O; } }; // C maps in a vector: a key is beside the pointer
struct A2 { TCMap<CSt, TCVector<CObj *>> m_M; CObj m_O; void f(CSt const &_k) { auto &V = m_M[_k]; V[0] = &m_O; } }; // C
struct A3 { TCMap<CSt, TCMap<CSt, CObj *>> m_M; CObj m_O; void f(CSt const &_k) { m_M[_k][_k] = &m_O; } }; // C
struct A4 { TCOwn<TCMap<CSt, CItem>> m_p; CObj m_O; void f(CSt const &_k) { (*m_p)[_k].m_pO = &m_O; } }; // C
struct A5 { TCMap<CSt, TCMap<CSt, CEnd>> m_M; CObj m_O; void f(CSt const &_k) { m_M[_k][_k].m_p = &m_O; } }; // W the value's end reads it
// CHECK-MESSAGES: :[[@LINE-1]]:99: warning: 'm_O' ends before 'm_M' when their object is destroyed, since it is made after it,{{.*}}
struct A6 { TCOwn<TCMap<CSt, CEnd>> m_p; CObj m_O; void f(CSt const &_k) { (*m_p)[_k].m_p = &m_O; } }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:93: warning: 'm_O' ends before 'm_p' when their object is destroyed, since it is made after it,{{.*}}
struct CX { CSt m_s; CObj *m_p = nullptr; DMibReturnsPart() CObj *&f_Ptr(); }; struct CXe { CSt m_s; CObj *m_p = nullptr; ~CXe(); DMibReturnsPart() CObj *&f_Ptr(); };
struct B1 { CX m_X; CObj m_O; void f() { m_X.f_Ptr() = &m_O; } }; // C the accessor gives the pointer, a text is beside it
struct B2 { TCMap<CSt, CX> m_M; CObj m_O; void f(CSt const &_k) { m_M[_k].f_Ptr() = &m_O; } }; // C
struct B3 { CXe m_X; CObj m_O; void f() { m_X.f_Ptr() = &m_O; } }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'm_O' ends before 'm_X' when their object is destroyed, since it is made after it,{{.*}}
struct CNumbers { TCDec<int> m_Ids; CObj *m_p = nullptr; DMibReturnsPart() CObj *&f_Ptr(); }; struct CNumbersE { TCDec<int> m_Ids; CEnd m_E; DMibReturnsPart() CObj const *&f_Ptr(); };
struct B4 { CNumbers m_X; CObj m_O; void f() { m_X.f_Ptr() = &m_O; } }; // C a collection of numbers is beside it
struct B5 { TCDec<TCDec<CNumbers>> m_X; CObj m_O; void f() { m_X.f_Get().f_Get().m_p = &m_O; } }; // C
struct B6 { CNumbersE m_X; CObj m_O; void f() { m_X.f_Ptr() = &m_O; } }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: 'm_O' ends before 'm_X' when their object is destroyed, since it is made after it,{{.*}}
struct CBytes { CBytes(); ~CBytes(); alignas(8) unsigned char m_St[8]; DMibReturnsPart() CObj const *&f_Ptr(); }; struct CVoid { ~CVoid(); void const *m_p = nullptr; DMibReturnsPart() CObj const *&f_Ptr(); };
struct B7 { CBytes m_X; CObj m_O; void f() { m_X.f_Ptr() = &m_O; } }; // W no member shows where: in the bytes
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 'm_O' ends before 'm_X' when their object is destroyed, since it is made after it,{{.*}}
struct B8 { CVoid m_X; CObj m_O; void f() { m_X.f_Ptr() = &m_O; } }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: 'm_O' ends before 'm_X' when their object is destroyed, since it is made after it,{{.*}}
template <unsigned... t_i> struct TCIndices { }; template <unsigned t_i, typename t_C> struct TCLeaf { t_C m_Value; void f_Swap(TCLeaf &_o); }; template <typename t_CI, typename... tp_C> struct TCTupleImpl; template <unsigned... tp_i, typename... tp_C> struct TCTupleImpl<TCIndices<tp_i...>, tp_C...> : TCLeaf<tp_i, tp_C>... { void f_Swap(TCTupleImpl &_o); };
template <typename t_A, typename t_B> struct TCPairLike { TCTupleImpl<TCIndices<0, 1>, t_A, t_B> m_Base; DMibReturnsPart() t_A &f_First(); void f_Swap(TCPairLike &_o); }; template <typename t_A, typename t_B> void fg_Uses(TCPairLike<t_A, t_B> &_t) { TCIndices<0, 1> I; (void)I; }
struct C1 { TCPairLike<CObj *, CSt> m_t; CObj m_O; void f() { m_t.f_First() = &m_O; } }; // C the other element's end
struct C2 { TCPairLike<CEnd, CSt> m_t; CObj m_O; void f() { m_t.f_First().m_p = &m_O; } }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: 'm_O' ends before 'm_t' when their object is destroyed, since it is made after it,{{.*}}
void c3(TCPairLike<CObj *, CSt> &_t) { fg_Uses(_t); } // C the indices are defined by this: no answer above depends on it
template <typename t_C> struct TCGuard { t_C *m_p = nullptr; void f_Set(DMibKeepsArgument t_C *_p); void f_Clear(); ~TCGuard(); }; template <typename t_C> struct TCRef { t_C *m_p = nullptr; void f_Set(DMibKeepsArgument t_C *_p); void f_Clear(); ~TCRef() = default; };
struct D1 { TCGuard<CObj> m_G; CObj m_O; void f() { m_G.f_Set(&m_O); } }; // W a guard that can be cleared is no collection of what it guards
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: 'm_O' ends before 'm_G' when their object is destroyed, since it is made after it,{{.*}}
struct D2 { TCGuard<CObj> m_G; CObj m_O; void f() { m_G.m_p = &m_O; } }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: 'm_O' ends before 'm_G' when their object is destroyed, since it is made after it,{{.*}}
struct D3 { TCRef<CObj> m_G; CObj m_O; void f() { m_G.f_Set(&m_O); } }; // C
struct D4 : TCGuard<CObj> { CObj m_O; void f() { f_Set(&m_O); } }; // W a base: the advice names it
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 'm_O' ends before 'TCGuard<CObj>' when their object is destroyed, since it is made after it,{{.*}}'TCGuard<CObj>' is a base, which is made before every member: move 'm_O' to a base declared before it, or make both members, 'm_O' first,{{.*}}
// An answer doesn't depend on whether something else in the file defines a template class.
struct CObjP { CObj *m_pO = nullptr; }; template <typename t_C> struct TCThing { t_C m_v; }; template <typename t_C> struct TCThing2 { t_C m_v; }; struct CUnknown;
struct CTh { TCThing<int> *m_pT = nullptr; ~CTh(); }; struct CMix { CObjP m_I; CTh m_T; DMibReturnsPart() CObj *&f_Ptr(); }; struct CTh2 { TCThing2<int> *m_pT = nullptr; ~CTh2(); }; struct CMix2 { CObjP m_I; CTh2 m_T; DMibReturnsPart() CObj *&f_Ptr(); }; struct CTh3 { CUnknown *m_pT = nullptr; ~CTh3(); }; struct CMix3 { CObjP m_I; CTh3 m_T; DMibReturnsPart() CObj *&f_Ptr(); };
struct E1 { CMix m_X; CObj m_O; void f() { m_X.f_Ptr() = &m_O; } }; // C nothing defines TCThing<int>
struct E2 { CMix2 m_X; CObj m_O; void f() { m_X.f_Ptr() = &m_O; } }; // C the next line does
int fg_Def(TCThing2<int> &_t) { return _t.m_v; }
struct E3 { CMix3 m_X; CObj m_O; void f() { m_X.f_Ptr() = &m_O; } }; // W a class that isn't known
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: 'm_O' ends before 'm_X' when their object is destroyed, since it is made after it,{{.*}}

// A guard made by its constructor before what it guards, whose parameter is a reference to the template's argument.
template <typename t_CLock> struct TCLock { t_CLock *m_p; TCLock(DMibKeepsArgument t_CLock &_Lock) : m_p(&_Lock) {} TCLock(TCLock const &) = delete; ~TCLock(); };
struct F1 { TCLock<CObj> m_Lock; CObj m_O; F1() : m_Lock(m_O) {} }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'm_O' ends before 'm_Lock' when their object is destroyed, since it is made after it,{{.*}}
struct F2 { CObj m_O; TCLock<CObj> m_Lock; F2() : m_Lock(m_O) {} }; // C the order

// Which pointer is a container's storage is told by the declaration, not by its type (R319): one beside what an accessor gives is a
// pointer like any other; and that a class owns an array of pointers doesn't say that its end leaves alone what they point to.
namespace NStorage {
struct CPlainO { int m_n = 0; }; void fg_R(CPlainO const *_p);
struct CPart { CPlainO m_O; CPlainO *m_p = &m_O; ~CPart() { fg_R(m_p); } DMibReturnsPart() CPlainO &f_Get() { return m_O; } }; struct CParts { CPlainO m_a[4]; CPlainO *m_pCur = nullptr; ~CParts() { fg_R(m_pCur); } DMibReturnsPart() CPlainO &f_At(int _i) { return m_a[_i]; } }; struct CPartB : CPart {};
struct CArray { DMibOwnedPart CPlainO **m_pp = new CPlainO *[4]{}; ~CArray() { fg_R(m_pp[0]); delete[] m_pp; } void f_Add(DMibKeepsArgument CPlainO *_p) { m_pp[0] = _p; } DMibReturnsPart() CPlainO *&f_At(int _i) { return m_pp[_i]; } };
template <typename t_C> struct TCDeletes { DMibOwnedPart t_C **m_pp = new t_C *[4]{}; ~TCDeletes() { delete m_pp[0]; delete[] m_pp; } void f_Add(DMibKeepsArgument t_C *_p) { m_pp[0] = _p; } };
template <typename t_C> struct TCUntold { DMibOwnedPart t_C *m_pp = new t_C[4]{}; ~TCUntold() { delete[] m_pp; } void f_Add(DMibKeepsArgument t_C const &_p) { m_pp[0] = _p; } };
struct H1 { CPart m_G; CPlainO m_O; void f() { m_G.m_p = &m_O; } }; // W the accessor gives its own member, the pointer is another
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'm_O' ends before 'm_G' when their object is destroyed, since it is made after it,{{.*}}
struct H2 { CParts m_G; CPlainO m_O; void f() { m_G.m_pCur = &m_O; } }; // W a pointer to the current element
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: 'm_O' ends before 'm_G' when their object is destroyed, since it is made after it,{{.*}}
struct H3 { struct CIn { CPartB m_G; int m_n; } m_S; CPlainO m_O; void f() { m_S.m_G.m_p = &m_O; } }; // W in a base, in a struct
// CHECK-MESSAGES: :[[@LINE-1]]:92: warning: 'm_O' ends before 'm_S' when their object is destroyed, since it is made after it,{{.*}}
struct H4 { CArray m_G; CPlainO m_O; void f() { m_G.f_Add(&m_O); } }; // W its end reads what they point to
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: 'm_O' ends before 'm_G' when their object is destroyed, since it is made after it,{{.*}}
struct H5 { CArray m_G; CPlainO m_O; void f() { m_G.f_At(0) = &m_O; } }; // W by its accessor
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: 'm_O' ends before 'm_G' when their object is destroyed, since it is made after it,{{.*}}
struct H6 { TCDeletes<CPlainO> m_G; CPlainO m_O; void f() { m_G.f_Add(&m_O); } }; // W its end deletes it
// CHECK-MESSAGES: :[[@LINE-1]]:71: warning: 'm_O' ends before 'm_G' when their object is destroyed, since it is made after it,{{.*}}
struct H7 { TCUntold<CPlainO *> m_G; CPlainO m_O; void f() { m_G.f_Add(&m_O); } }; // W no declared container
// CHECK-MESSAGES: :[[@LINE-1]]:72: warning: 'm_O' ends before 'm_G' when their object is destroyed, since it is made after it,{{.*}}
struct H8 { TCDec<CPlainO *> m_G; CPlainO m_O; CPlainO *m_pO; void f() { m_G.f_Add(m_pO); m_G.f_Get() = &m_O; } }; // C a declared container of pointers
void h9() { CPart G; CPlainO O; G.m_p = &O; } // W the same of two locals
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'O' ends with its scope, but what refers to it is kept here {{.*}}
void i1() { CArray G; CPlainO O; G.f_Add(&O); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'O' ends with its scope, but what refers to it is kept here {{.*}}
void i2() { TCDeletes<CPlainO> G; CPlainO O; G.f_Add(&O); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'O' ends with its scope, but what refers to it is kept here {{.*}}
}

// A pointer that is moved in a container: the member that the store names, also in an anonymous struct or union (R319), is of the
// class that has a name around it.
namespace NStepped {
struct CO { int m_n = 0; }; struct CNamedS { struct CIn { CO const *m_p; int m_n; } m_I; ~CNamedS(); }; struct CPlainS { struct { CO const *m_p; int m_n; }; };
struct CAnS { struct { CO const *m_p; int m_n; }; ~CAnS(); }; struct CAnU { union { CO const *m_p; long m_l; }; ~CAnU(); }; struct CAnN { union { struct { CO const *m_p; int m_n; }; long m_l; }; ~CAnN(); };
void a1() { TCDec<CAnS> V; CO O; CAnS *p = &V.f_Get(); ++p; p->m_p = &O; } // W an anonymous struct
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: 'O' ends with its scope, but what refers to it is kept here {{.*}}
void a2() { TCDec<CAnU> V; CO O; CAnU *p = &V.f_Get(); ++p; p->m_p = &O; } // W an anonymous union
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: 'O' ends with its scope, but what refers to it is kept here {{.*}}
void a3() { TCDec<CAnN> V; CO O; CAnN *p = &V.f_Get(); ++p; p->m_p = &O; } // W a struct in a union
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: 'O' ends with its scope, but what refers to it is kept here {{.*}}
void a4() { TCDec<CNamedS> V; CO O; CNamedS *p = &V.f_Get(); ++p; p->m_I.m_p = &O; } // W a named struct
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: 'O' ends with its scope, but what refers to it is kept here {{.*}}
void a5() { TCDec<CPlainS> V; CO O; CPlainS *p = &V.f_Get(); ++p; p->m_p = &O; } // C nothing reads it at its end
}
