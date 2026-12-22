// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// A closure with an explicit object parameter called where it is written, by `()` or by `operator ()`, is judged as its body
// written there (3.2): a view of a local taken out through it is reported at the store, the closure's captures are not.
// What an element of an OLDER map points to in a younger one is clean, by any of the forms: a pointer that nothing reads at
// the end (7.5.2, 7.5.4a). Marks: // W wrong, // C correct.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
struct CElem { CElem *m_pParent; };
struct CElemMap { CElemMap(); CElemMap(CElemMap const &); ~CElemMap(); DMibReturnsPart() CElem &operator [] (int _i); CElem **m_p; };
struct CKeeper { ~CKeeper(); void f_Set(DMibKeepsArgument int const *_p); int const *m_p; };
void fg_Keep(DMibKeepsArgument int const *_p);
inline int const *g_p;
void f_YoungerDirect() { CElemMap Builds; CElemMap Rules; auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; } // C
void f_YoungerImplicit() { CElemMap Builds; CElemMap Rules; [&] { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }(); } // C
void f_YoungerExplicit() { CElemMap Builds; CElemMap Rules; [&](this auto &&) { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }(); } // C
void f_YoungerExplicitOperator() { CElemMap Builds; CElemMap Rules; [&](this auto &&) { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }.operator ()(); } // C
void f_YoungerExplicitValueOperator() { CElemMap Builds; CElemMap Rules; [&](this auto) { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }.operator ()(); } // C
void f_OlderDirect() { CElemMap Rules; CElemMap Builds; auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; } // C
void f_OlderImplicit() { CElemMap Rules; CElemMap Builds; [&] { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }(); } // C
void f_OlderExplicit() { CElemMap Rules; CElemMap Builds; [&](this auto &&) { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }(); } // C
void f_OlderExplicitOperator() { CElemMap Rules; CElemMap Builds; [&](this auto &&) { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }.operator ()(); } // C
void f_OlderExplicitValueOperator() { CElemMap Rules; CElemMap Builds; [&](this auto) { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }.operator ()(); } // C
void f_InnerDirect() { CElemMap Builds; { CElemMap Rules; auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:114: warning: 'Rules' ends with its scope, but what refers to it is kept here in 'Builds', which is{{.*}}
void f_InnerImplicit() { CElemMap Builds; { CElemMap Rules; [&] { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:122: warning: 'Rules' ends with its scope, but what refers to it is kept here in 'Builds', which is{{.*}}
void f_InnerExplicit() { CElemMap Builds; { CElemMap Rules; [&](this auto &&) { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:136: warning: 'Rules' ends with its scope, but what refers to it is kept here in 'Builds', which is{{.*}}
void f_InnerExplicitOperator() { CElemMap Builds; { CElemMap Rules; [&](this auto &&) { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }.operator ()(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:144: warning: 'Rules' ends with its scope, but what refers to it is kept here in 'Builds', which is{{.*}}
void f_InnerExplicitValueOperator() { CElemMap Builds; { CElemMap Rules; [&](this auto) { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }.operator ()(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:146: warning: 'Rules' ends with its scope, but what refers to it is kept here in 'Builds', which is{{.*}}
void f_GlobalDirect() { int L = 0; g_p = &L; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
void f_GlobalImplicit() { int L = 0; [&] { g_p = &L; }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
void f_GlobalExplicit() { int L = 0; [&](this auto &&) { g_p = &L; }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
void f_GlobalExplicitOperator() { int L = 0; [&](this auto &&) { g_p = &L; }.operator ()(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:72: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
void f_GlobalExplicitValueOperator() { int L = 0; [&](this auto) { g_p = &L; }.operator ()(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
void f_PointerDirect() { CElem *p = nullptr; { CElem R; p = &R; } (void)p->m_pParent; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: 'R' ends with its scope, but what refers to it is kept here in 'p', which is declared{{.*}}
void f_PointerImplicit() { CElem *p = nullptr; { CElem R; [&] { p = &R; }(); } (void)p->m_pParent; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'R' ends with its scope, but what refers to it is kept here in 'p', which is declared{{.*}}
void f_PointerExplicit() { CElem *p = nullptr; { CElem R; [&](this auto &&) { p = &R; }(); } (void)p->m_pParent; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: 'R' ends with its scope, but what refers to it is kept here in 'p', which is declared{{.*}}
void f_PointerExplicitOperator() { CElem *p = nullptr; { CElem R; [&](this auto &&) { p = &R; }.operator ()(); } (void)p->m_pParent; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:91: warning: 'R' ends with its scope, but what refers to it is kept here in 'p', which is declared{{.*}}
void f_PointerExplicitValueOperator() { CElem *p = nullptr; { CElem R; [&](this auto) { p = &R; }.operator ()(); } (void)p->m_pParent; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:93: warning: 'R' ends with its scope, but what refers to it is kept here in 'p', which is declared{{.*}}
void f_CallDirect() { int L = 0; fg_Keep(&L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter dec{{.*}}
void f_CallImplicit() { int L = 0; [&] { fg_Keep(&L); }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter dec{{.*}}
void f_CallExplicit() { int L = 0; [&](this auto &&) { fg_Keep(&L); }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter dec{{.*}}
void f_CallExplicitOperator() { int L = 0; [&](this auto &&) { fg_Keep(&L); }.operator ()(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:72: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter dec{{.*}}
void f_CallExplicitValueOperator() { int L = 0; [&](this auto) { fg_Keep(&L); }.operator ()(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter dec{{.*}}
void f_KeeperDirect() { CKeeper K; { int L = 0; K.f_Set(&L); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'L' ends with its scope, but what refers to it is kept here in 'K', which is declared{{.*}}
void f_KeeperImplicit() { CKeeper K; { int L = 0; [&] { K.f_Set(&L); }(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: 'L' ends with its scope, but what refers to it is kept here in 'K', which is declared{{.*}}
void f_KeeperExplicit() { CKeeper K; { int L = 0; [&](this auto &&) { K.f_Set(&L); }(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:79: warning: 'L' ends with its scope, but what refers to it is kept here in 'K', which is declared{{.*}}
void f_KeeperExplicitOperator() { CKeeper K; { int L = 0; [&](this auto &&) { K.f_Set(&L); }.operator ()(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:87: warning: 'L' ends with its scope, but what refers to it is kept here in 'K', which is declared{{.*}}
void f_KeeperExplicitValueOperator() { CKeeper K; { int L = 0; [&](this auto) { K.f_Set(&L); }.operator ()(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:89: warning: 'L' ends with its scope, but what refers to it is kept here in 'K', which is declared{{.*}}
