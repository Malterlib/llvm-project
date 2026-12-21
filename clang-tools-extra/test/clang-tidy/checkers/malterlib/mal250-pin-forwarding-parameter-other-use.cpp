// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// A forwarding parameter that is only forwarded needs no declaration (4.6.1). One that is used in any other way is judged as
// any parameter, per instantiation: here of a reference to const, whose keep and return the body must declare.
#include "malterlib-actor-phase.h"
struct CD { int m_V = 0; };
inline CD const *g_p = nullptr;
void fg_Keep(DMibKeepsArgument CD const &_D);
int fg_Read(CD const &_D);
template <typename tf_P> void fg_StoresAddress(tf_P &&_p) { g_p = &_p; } // W(KEPT) [4.6.3]
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:67: warning: '_p' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where i{{.*}}
template <typename tf_P> void fg_GivesUnforwarded(tf_P &&_p) { fg_Keep(_p); } // W(KEPT) [4.6.3] not a forward
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:72: warning: '_p' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where i{{.*}}
template <typename tf_P> CD const &fg_Returns(tf_P &&_p) { return _p; } // W(KEPT) [4.6.3]
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:67: warning: '_p' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is returned here; declare it{{.*}}
template <typename tf_P> void fg_LocalThenStore(tf_P &&_p) { auto *p = &_p; g_p = p; } // W(KEPT) [4.6.3]
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:83: warning: '_p' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where i{{.*}}
template <typename tf_P> void fg_StoresDeclared(DMibKeepsArgument tf_P &&_p) { g_p = &_p; } // C [4.6.3] declared
template <typename tf_P> int fg_Reads(tf_P &&_p) { return _p.m_V + fg_Read(_p); } // C [4.6.3]
template <typename tf_P> void fg_Forwards(tf_P &&_p) { fg_Keep(fg_Forward<tf_P>(_p)); } // C [4.6.1] nothing in the forwarder is reported
void fg_Instantiate(CD const &_D) { fg_StoresAddress(_D); fg_GivesUnforwarded(_D); (void)fg_Returns(_D); fg_LocalThenStore(_D); fg_Reads(_D); } // C [4.6.3] the bodies are where it is reported
void fg_CallsForwarder() { CD L; fg_Forwards(L); } // W(KEPT) [4.6.1] the target keeps it
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:46: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); k{{.*}}
void fg_CallsReader() { CD L; fg_Reads(L); } // C [4.6.3]
