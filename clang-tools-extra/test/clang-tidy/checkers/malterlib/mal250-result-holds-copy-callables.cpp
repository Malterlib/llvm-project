// RUN: %check_clang_tidy -std=c++20-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', KeptConstParameters: true}}" -- -I %S/Inputs

// DMibResultHoldsCopyOfArgument, a function object whose constructor declares nothing (the framework's own), put whole into what outlives the local:
// the closure leaves with the result, whatever the keep rule can tell of it. W is a defect, C is right.

#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
namespace std { template <typename T> void swap(T &, T &); }
using namespace NMib::NConcurrency; using namespace NMib;
using NMib::NStr::CStr;
using CMap = NMib::NContainer::TCMap<int, int>;
using CKeyMap = NMib::NContainer::TCMap<CStr, int>;
namespace NMib::NCryptography { template <typename T> int fg_RandomID(T &, int); }
template <typename T> struct TCUniquePointer { T *m_p; TCUniquePointer(); TCUniquePointer(TCUniquePointer &&); TCUniquePointer &operator = (TCUniquePointer &&); T &operator * () const; T *operator -> () const; };
TCFuture<int> fg_Work(); void fg_May(); void fg_Change(CStr &o_K); void fg_Keep(CStr &); void fg_KeepP(CStr *); void fg_Take(CStr); void fg_Read(CStr const &);
bool fg_B(); CStr fg_AnyKey(); template <typename F> void fg_In(DMibRunsGivenFunctionInPlace F &&_f) { _f(); }
inline void *operator new(__SIZE_TYPE__, void *_p) noexcept { return _p; }
#define PH DMibActorPhase(Destroy) void
#define DE DMibActorEntries(Destroy)
#define HC [[clang::annotate("malterlib-result-holds-copy-of-argument")]]
#define KA [[clang::annotate("malterlib-keeps-argument")]]
namespace N3 {
using FF = TCFunction<void ()>; struct CBox { FF m_f; int m_n; }; CBox cp(HC FF const &_f); extern CBox g_Box; bool fg_C();
void b1() { int L = 0; g_Box = cp([&] { ++L; }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void b5() { int L = 0; throw cp([&] { ++L; }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void b6() { int L = 0; static CBox s = cp([&] { ++L; }); (void)s; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
CBox b7() { int L = 0; return fg_C() ? cp([&] { ++L; }) : CBox(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
struct CS2 { CBox m_B; void f() { int L = 0; m_B = cp([&] { ++L; }); } }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
DMibUnverified void b8() { int L = 0; g_Box = cp([&] { ++L; }); } // W (open)
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void b9() { int L = 0; g_Box = L ? cp([&] { ++L; }) : cp([] { }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
}
namespace N4 {
using FF = TCFunction<void ()>; struct CBox { FF m_f; int m_n; }; CBox cp(HC FF const &_f); CBox un(FF const &_f); extern CBox g_Box; bool fg_C();
struct CApp : CPhaseActor
{
	DE CMap mp_M; CBox mp_Box; int mp_n;
	PH c1() { int L = 0; mp_Box = cp([&] { ++L; }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
	PH c2() { int L = 0; mp_Box = un([&] { ++L; }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
	PH c3() { int L = 0; mp_Box = cp([&, this] { mp_M.f_Clear(); ++L; }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
	PH c4() { int L = 0; mp_Box.m_f = [&] { ++L; }; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
	PH c5() { int L = 0; mp_Box = un([&, this] { mp_M.f_Clear(); ++L; }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
	void c6() { int L = 0; mp_Box = cp([&] { ++mp_n; ++L; }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
};
}
namespace N5 {
struct FU { FU(); template <typename F> FU(F &&_f); FU(FU const &); FU &operator = (FU const &); void operator () () const; void *m_p; }; // a function object that declares nothing
struct FK { FK(); template <typename F> FK(KA F &&_f) : m_p(new auto(_f)) { } FK(DMibKeepsCopyOfArgument FK const &); FK &operator = (DMibKeepsCopyOfArgument FK const &); void operator () () const; void *m_p; }; // one that declares it
using FF = TCFunction<void ()>; template <typename T> struct TCB { T m_f; int m_n; }; template <typename T> TCB<T> cp(HC T const &_f); template <typename T> TCB<T> un(T const &_f); extern TCB<FF> g_F; extern TCB<FU> g_U; extern TCB<FK> g_K; extern FF g_f; template <typename T> struct TCI { static TCB<T> cp(HC T const &_f); static TCB<T> un(T const &_f); };
void h1() { int L = 0; g_F = TCI<FF>::cp([&] { ++L; }); } // W the headers' own TCFunction
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void h2() { int L = 0; TCB<FF> B = TCI<FF>::cp([&] { ++L; }); g_F = B; } // W through a local
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void h3() { int L = 0; g_f = TCI<FF>::cp([&] { ++L; }).m_f; } // W a member of it
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void h4() { int L = 0; FF f = [&] { ++L; }; g_F = TCI<FF>::cp(f); } // W named
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void h5() { int L = 0; auto l = [&] { ++L; }; g_F = TCI<FF>::cp(l); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
TCB<FF> h6() { int L = 0; return TCI<FF>::cp([&] { ++L; }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void h7() { int L = 0; g_f = [&] { ++L; }; } // W plain
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void k1() { int L = 0; g_K = TCI<FK>::cp([&] { ++L; }); } // W declared
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:43: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void k2() { int L = 0; g_K = TCI<FK>::un([&] { ++L; }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
}
namespace N6 {
using FF = TCFunction<void ()>; struct CBox { FF m_f; int m_n; }; CBox cp(HC FF const &_f);
struct CApp : CPhaseActor { DE CMap mp_M; CBox mp_Box; int mp_n; void f() { mp_Box = cp([this] { ++mp_n; }); } };
}
