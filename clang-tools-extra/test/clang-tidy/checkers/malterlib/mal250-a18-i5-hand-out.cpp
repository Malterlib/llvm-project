// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Assignment 18 (the fifth engine audit's var/hofp.cpp, item 5): proofs only from the specification's closed list on value
// forms, a view consumed where it is formed or reported there, pointer formation by name, every refused function of an
// annotated translation unit warned, the hand-out rule narrowed (CONTRACTS.md §2.5.0 after the fifth audit). Every
// report of the new engine pinned; lines marked B are bugs.
#include "malterlib-actor-phase.h"
// (d) false positives: correct code that hands out this or calls member functions in constructors.
inline constexpr int gc_X = 1;
void fg_Need(DMibStaticStorage int const *_p);
struct CRegistry { void f_Add(void *_p); };
CRegistry &fg_Registry();
struct COwnerRef { explicit COwnerRef(void *_pOwner) : m_pOwner(_pOwner) {} void *m_pOwner; };
template <typename T> struct TCBackRef { explicit TCBackRef(T &_Owner) : m_pOwner(&_Owner) {} T *m_pOwner; };
// f1: a member that keeps a back pointer to its owner, declared before the annotated member
struct F1 { COwnerRef m_Ref; DMibStaticStorage char const *m_pName = "x"; F1() : m_Ref(this) {} }; // C
struct F1b { TCBackRef<F1b> m_Ref{*this}; DMibStaticStorage char const *m_pName = "x"; }; // W (Assignment 91 item 4: a closure that leaves, made while m_pName has no value: what it reads isn't looked at)
F1b g_F1b;
// f2: registration in the constructor body after every member has its value
struct F2 { DMibStaticStorage char const *m_pName = "x"; F2() { fg_Registry().f_Add(this); } }; // C
// f3: a member function computing a size called before the annotated member, not reading it
struct F3 { int m_Size; DMibStaticStorage char const *m_pName = "x"; static int fs_Compute() { return 1; } int f_Compute() const { return 2; } F3() : m_Size(f_Compute()) {} }; // C
// f4: a callback member capturing this, run later
struct F4 { NMib::NFunction::TCFunction<void ()> m_fOnChange; DMibStaticStorage char const *m_pName = "x"; F4() : m_fOnChange([this] { fg_Need(reinterpret_cast<int const *>(m_pName)); }) {} }; // C, but reported: a callback kept in a member that reads a member declared after it (CONTRACTS.md §2.5.0, after the sixth audit)
// CHECK-MESSAGES: :[[@LINE-1]]:128: warning: 'm_pName' is declared to point to what has static storage duration (DMibStaticStorage), but is read here before it is g{{.*}}
// f5: base class given this (CRTP-like registration)
struct B5 { explicit B5(void *_pDerived); };
struct F5 : B5 { DMibStaticStorage char const *m_pName = "x"; F5() : B5(this) {} }; // C
// f6: copy constructor that copies members in order
struct F6 { DMibStaticStorage char const *m_pName = "x"; int m_i = 0; F6() = default; F6(F6 const &_O) : m_pName(_O.m_pName), m_i(_O.m_i) {} }; // C
// f7: a member initializer that passes a sibling member already built by reference
struct CSink { void f_Take(int &_i); };
struct F7 { int m_A = 0; DMibStaticStorage char const *m_pName = "x"; int m_B; F7(CSink &_s) : m_B((_s.f_Take(m_A), 1)) {} }; // C
// f8: delegating to a constructor that takes this-based state
struct F8 { DMibStaticStorage char const *m_pName; int m_i; F8(char const *_p, int _i); F8() : F8("y", 0) {} }; // C
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'm_pName' is declared to point to what has static storage duration (DMibStaticStorage), but has no default member i{{.*}}
// f9: a member of class type whose constructor gets the owner by reference and only stores it, annotated member LATER
struct F9 { TCBackRef<F9> m_Ref; int m_i; DMibStaticStorage char const *m_pName = "x"; F9() : m_Ref(*this), m_i(0) {} }; // C
// f10: std::function-like member default member initializer capturing this
struct F10 { NMib::NFunction::TCFunction<void ()> m_f = [this] { (void)this; }; DMibStaticStorage char const *m_pName = "x"; }; // C
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'm_pName' is declared to point to what has static storage du{{.*}}
F10 g_F10;
// f11: a constructor that calls a const member to log, before members
struct F11 { int m_i; DMibStaticStorage char const *m_pName = "x"; void f_Log() const; F11() : m_i((f_Log(), 0)) {} }; // C? f_Log may read m_pName: by the rule's definition a possible read
// f12: a mem-init list that names members in order, last one reads an earlier annotated one
struct F12 { DMibStaticStorage char const *m_pName; DMibStaticStorage char const *m_pAlias; F12() : m_pName("x"), m_pAlias(m_pName) {} }; // C
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'm_pName' is declared to point to what has static storage duration (DMibStaticStorage), but has no default member i{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:83: warning: 'm_pAlias' is declared to point to what has static storage duration (DMibStaticStorage), but has no default member {{.*}}
// f13: an aggregate that holds a pointer to itself, built by designated initializers
struct F13 { DMibStaticStorage char const *m_pName = "x"; F13 *m_pSelf = this; }; // C
F13 g_F13;
// f14: placement of the annotated member first, then everything else handed out
struct F14 { DMibStaticStorage char const *m_pName = "x"; COwnerRef m_Ref{this}; }; // C
F14 g_F14;
