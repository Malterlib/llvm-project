// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-cast-away-const.Enabled: true, malterlib-cast-away-const.AddressResultFunctions: 'pthread_self'}}" -- -I %S/Inputs

// The platform's integer addresses (W reported, C clean): an external function AddressResultFunctions lists gives an
// integer that holds an address, credited as one declared DMibCastsAwayConst; a pointer into a non-default address
// space made from an integer is no site, and an integer loaded through one is taken as an integer declared so. An integer local doesn't peel: one holding such a load is an integer whose making isn't seen.
#include "malterlib-actor-phase.h"
#define DMibCastsAwayConst [[clang::annotate("malterlib-casts-away-const")]]
typedef unsigned long umint;
extern "C" unsigned long pthread_self();
extern "C" unsigned long pthread_other();
struct CD { int m_V; };
DMibCastsAwayConst umint fSelf() { return (umint)pthread_self(); } // C listed
DMibCastsAwayConst umint fOther() { return (umint)pthread_other(); } // W not listed
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: a pointer to non-const is made here from 'pthread_other', an integer that isn't declared to hold one{{.*}}
CD *f1() { return (CD *)fSelf(); } // C
CD *f2() { return (CD *)pthread_self(); } // C listed
DMibCastsAwayConst umint fTls(umint _iOffset) { return *(umint __attribute__((address_space(257))) *)(_iOffset); } // C at both sites
DMibCastsAwayConst umint fTlsLocal(umint _iOffset) { umint __attribute__((address_space(257))) *pAddress = (umint __attribute__((address_space(257))) *)(_iOffset); umint Return = *pAddress; return Return; } // W only the local, which doesn't peel
// CHECK-MESSAGES: :[[@LINE-1]]:198: warning: a pointer to non-const is made here from 'Return'{{.*}}
umint fTlsPlain(umint _iOffset) { return *(umint __attribute__((address_space(257))) *)(_iOffset); } // C nothing declared receives it
CD *f3(umint _iOffset) { return (CD *)*(umint __attribute__((address_space(257))) *)(_iOffset); } // C what such a slot holds is taken as an integer declared so
