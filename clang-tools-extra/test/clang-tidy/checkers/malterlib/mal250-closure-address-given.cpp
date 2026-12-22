// RUN: %check_clang_tidy -check-suffixes=OFF -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffixes=ON -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// The address of a closure given to a parameter to const that declares nothing (R168 (a)). With the option KeptConstParameters off and on (W|C: off|on). W: reported, C: clean.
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

using FN = TCFunction<void ()>; inline FN g_f; inline int g_n;
template <typename T> void fg_Cp(T const *_p) { g_f = *_p; } void fg_No(void const *_p); template <typename T> void fg_CpR(T const &_r) { g_f = _r; }
struct CA1 : CPhaseActor { DE CMap mp_M; CA1() { auto l = [this] { mp_M.f_Clear(); }; fg_Cp(&l); } }; // W copied out by its address
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:68: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:68: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct CA2 : CPhaseActor { DE CMap mp_M; CA2() { auto l = [this] { mp_M.f_Clear(); }; fg_No(&l); } }; // W the same, no body here
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:68: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:68: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct CA3 : CPhaseActor { DE CMap mp_M; CA3() { auto l = [this] { mp_M.f_Clear(); }; fg_CpR(l); } }; // W by reference
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:68: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:68: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct CA4 : CPhaseActor { DE CMap mp_M; CA4() { auto l = [this] { mp_M.f_Clear(); }; l(); fg_Cp(&l); } }; // W also called
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:68: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:68: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
void f1() { int L = 0; auto l = [&] { g_n = L; }; fg_Cp(&l); } // C|W a local captured by reference
// CHECK-MESSAGES-ON: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void f2() { int L = 0; auto l = [&] { g_n = L; }; fg_No(&l); } // C|W the same, no body here
// CHECK-MESSAGES-ON: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void f3() { int L = 0; auto l = [&] { g_n = L; }; fg_CpR(l); } // C|W by reference
// CHECK-MESSAGES-ON: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
