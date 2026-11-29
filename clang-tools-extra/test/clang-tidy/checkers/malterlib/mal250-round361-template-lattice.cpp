// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 361, keeps-function finding 1: holdsCallable searches each record and
// template once; a lattice of class templates with 8 dependent bases at each
// of 9 levels, never instantiated (8.5 s in
// 69332a8f6a53), finishes at once. Nothing is
// reported.
#include "malterlib-concurrency.h"
template <class T> struct L0 {};
template <class T> struct L1 : L0<T>, L0<T*>, L0<T**>, L0<T***>, L0<T****>, L0<T*****>, L0<T******>, L0<T*******> {};
template <class T> struct L2 : L1<T>, L1<T*>, L1<T**>, L1<T***>, L1<T****>, L1<T*****>, L1<T******>, L1<T*******> {};
template <class T> struct L3 : L2<T>, L2<T*>, L2<T**>, L2<T***>, L2<T****>, L2<T*****>, L2<T******>, L2<T*******> {};
template <class T> struct L4 : L3<T>, L3<T*>, L3<T**>, L3<T***>, L3<T****>, L3<T*****>, L3<T******>, L3<T*******> {};
template <class T> struct L5 : L4<T>, L4<T*>, L4<T**>, L4<T***>, L4<T****>, L4<T*****>, L4<T******>, L4<T*******> {};
template <class T> struct L6 : L5<T>, L5<T*>, L5<T**>, L5<T***>, L5<T****>, L5<T*****>, L5<T******>, L5<T*******> {};
template <class T> struct L7 : L6<T>, L6<T*>, L6<T**>, L6<T***>, L6<T****>, L6<T*****>, L6<T******>, L6<T*******> {};
template <class T> struct L8 : L7<T>, L7<T*>, L7<T**>, L7<T***>, L7<T****>, L7<T*****>, L7<T******>, L7<T*******> {};
template <class T> struct L9 : L8<T>, L8<T*>, L8<T**>, L8<T***>, L8<T****>, L8<T*****>, L8<T******>, L8<T*******> {};
struct CRun { TCFuture<int> operator () () const; };
DMibKeepsGivenFunction void fg_K(L9<int> const &_x, CRun _f);
