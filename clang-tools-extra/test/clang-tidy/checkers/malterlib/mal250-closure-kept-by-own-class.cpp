// RUN: %check_clang_tidy -check-suffixes=OFF -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffixes=ON -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// A closure given to what a class of its own is declared to keep, by its destructor or a later function given out; only a listed container is one. With the option KeptConstParameters off and on (W|C: off|on). W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
#include "malterlib-concurrency.h"
struct CLock { ~CLock(); void f_Use(); int m_n; }; struct CFo { template <typename F> CFo(DMibKeepsArgument F &&_f) : m_p(new auto(_f)) {} CFo(DMibKeepsCopyOfArgument CFo const &_o); ~CFo(); void operator () () const; void *m_p; }; inline CFo *g_pO; void fg_Out(CFo const &_f);
struct SPd { void f_Set(DMibKeepsArgument CFo const &_f); ~SPd() { fg_Out(*m_p); } CFo *m_p; };
struct SPn { void f_Set(DMibKeepsArgument CFo const &_f); CFo *m_p; };
struct SVd { void f_Set(DMibKeepsArgument CFo const &_f); ~SVd(); CFo m_f; SVd(); };
struct SVn { void f_Set(DMibKeepsArgument CFo const &_f); CFo m_f; SVn(); };
struct SEd { void f_Set(DMibKeepsArgument CFo const &_f); ~SEd(); int m_n; };
struct SFd { void f_Set(DMibKeepsArgument CFo const &_f); void f_Give(); void *m_p; };
void n01() { CLock M; SPd B; B.f_Set([&] { M.f_Use(); }); } // C|W a pointer, a destructor
// CHECK-MESSAGES-ON: :[[@LINE-1]]:39: warning: 'M' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void n02() { CLock M; SPn B; B.f_Set([&] { M.f_Use(); }); } // C|W a pointer, none
// CHECK-MESSAGES-ON: :[[@LINE-1]]:39: warning: 'M' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void n03() { CLock M; SVd B; B.f_Set([&] { M.f_Use(); }); } // C|W a value, a destructor
// CHECK-MESSAGES-ON: :[[@LINE-1]]:39: warning: 'M' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void n04() { CLock M; SVn B; B.f_Set([&] { M.f_Use(); }); } // C|W a value, none (known: right C)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:39: warning: 'M' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void n05() { CLock M; SEd B; B.f_Set([&] { M.f_Use(); }); } // C|W a number, a destructor
// CHECK-MESSAGES-ON: :[[@LINE-1]]:39: warning: 'M' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void n06() { CLock M; SFd B; B.f_Set([&] { M.f_Use(); }); B.f_Give(); } // C|W given out by a later function
// CHECK-MESSAGES-ON: :[[@LINE-1]]:39: warning: 'M' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void n07() { CLock M; SPd B; auto l = [&] { M.f_Use(); }; B.f_Set(l); } // C|W named
// CHECK-MESSAGES-ON: :[[@LINE-1]]:40: warning: 'M' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void n08() { CLock M; { SPd B; B.f_Set([&] { M.f_Use(); }); } } // C|W in a block
// CHECK-MESSAGES-ON: :[[@LINE-1]]:41: warning: 'M' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void n09() { [&] { CLock M; SPd B; B.f_Set([&] { M.f_Use(); }); }(); } // C|C in a closure on the spot
struct EPd { template <typename F> EPd(DMibKeepsArgument F &&_f) : m_p(new auto(_f)) {} EPd(EPd &&); ~EPd(); void *m_p; };
void n10() { CLock M; NMib::NContainer::TCVector<CFo> V; V.f_Insert([&] { M.f_Use(); }); for (auto &f : V) f(); } // C|W a listed container
// CHECK-MESSAGES-ON: :[[@LINE-1]]:70: warning: 'M' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void n11() { CLock M; NMib::NContainer::TCVector<EPd> V; V.f_Insert([&] { M.f_Use(); }); } // C|W its element gives it out
// CHECK-MESSAGES-ON: :[[@LINE-1]]:70: warning: 'M' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
