// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Engine audit, lost line 348 p3:26: `DMibStaticStorage int const &r = 5`
// binds an annotated reference to a temporary (CONTRACTS.md §2.5.0: an
// annotated reference is never folded; its binding is a sink).
#include "malterlib-actor-phase.h"
int const g_Value = 0;
int const *fg_Heap();
struct CHolder { DMibStaticStorage int const *m_p = nullptr; };
struct CX { int m_V = 0; };
CX operator+(CX, DMibStaticStorage int const *_p);
struct CConv { CConv(DMibStaticStorage int const *_p); };
void fg_Conv(CConv);
template <class... T> void fg_Pack(DMibStaticStorage T const *... _p);
void fg_Default(DMibStaticStorage int const *_p = fg_Heap());
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
DMibStaticStorage int const *g_pDyn = fg_Heap();
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'g_pDyn' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here{{.*}}
template <class T> DMibStaticStorage T const *g_pT = fg_Heap();
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'g_pT<int>' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it h{{.*}}
template <class T> struct TCS { DMibStaticStorage inline static int const *s_p = fg_Heap(); };
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: 's_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
int fg_UseT() { return *g_pT<int> + *TCS<int>::s_p; }
struct D : CHolder {};
struct CDerivedCtor : CHolder { using CHolder::CHolder; };
void fg_All(int i)
{
	int Local = 1;
	CX x; x = x + &Local;                                    // a
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
	fg_Conv(&Local);                                         // b
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
	auto *pNew = new CHolder{&Local};                        // c
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
	CHolder Paren(&Local);                                   // d
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
	CHolder Desig{.m_p = &Local};                            // e
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
	fg_Pack(&Local, &g_Value);                               // j
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
	DMibStaticStorage int const &r = 5;                      // s
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'r' is declared to refer to what has static storage duration (DMibStaticStorage), but what is given to it here may {{.*}}
	D d{{&Local}};                                           // y
// CHECK-MESSAGES: :[[@LINE-1]]:7: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
	CHolder a[] = {{&Local}};                                // z
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
	auto [p] = CHolder{&Local};                              // cc
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
	(void)r; (void)pNew; (void)p; (void)a; (void)d;
}
