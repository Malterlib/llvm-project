// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: dump}}" %s -- -std=c++23 -fmalterlib-sized-destructors -I %S/Inputs 2>/dev/null | FileCheck %s
// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: count}}" %s -- -std=c++23 -fmalterlib-sized-destructors -I %S/Inputs 2>/dev/null | FileCheck %s --check-prefix=VERIFY --implicit-check-not=lowering-verify-at

// Fix list 4 of Assignment 35, item 3: `__builtin_malterlib_destroy(p, ppMemory)` (the fork's builtin under
// -fmalterlib-sized-destructors) is lowered as what it does: it reads the dynamic type for the address of the complete
// object (`dynamic_cast<void *>(p)`), runs the destructor of `*p`'s class as the explicit destructor call `p->~T()`
// does (a virtual call, the overrider when the dynamic type is known, throwing as that destructor can), ends the
// object's lifetime, stores the complete object's address into `*ppMemory`, and gives a number (the size). The lowering
// verifier is clean on it.

struct CB { virtual ~CB(); int m_V; };
struct CD final : CB { ~CD() override; };
struct CT { virtual ~CT() noexcept(false); };

unsigned long fg_Destroy(CB *_p, void **_ppMemory) { return __builtin_malterlib_destroy(_p, _ppMemory); }
// CHECK-LABEL: root fg_Destroy function
// CHECK:      %1 = load Local(_p)
// CHECK-NEXT: %2 = load Local(_ppMemory)
// CHECK-NEXT: %3 = deref %1
// CHECK-NEXT: %4 = load %3
// CHECK-NEXT: %5 = ptr dynamic [%1]
// CHECK-NEXT: call virtual CB::~CB [%3] ;
// CHECK-NEXT: endlife %3
// CHECK-NEXT: %6 = deref %2
// CHECK-NEXT: store assign %6 [%5]
// CHECK-NEXT: %7 = compute
// CHECK-NEXT: ret [%7]

void fg_Explicit(CB *_p) { _p->~CB(); }
// CHECK-LABEL: root fg_Explicit function
// CHECK:      call virtual CB::~CB [%2] ;
// CHECK-NEXT: endlife %2

unsigned long fg_DestroyFinal(CD *_p, void **_ppMemory) { return __builtin_malterlib_destroy(_p, _ppMemory); }
// CHECK-LABEL: root fg_DestroyFinal function
// CHECK:      call direct CD::~CD [%3] ;
// CHECK-NEXT: endlife %3

unsigned long fg_DestroyThrows(CT *_p, void **_ppMemory) { return __builtin_malterlib_destroy(_p, _ppMemory); }
// CHECK-LABEL: root fg_DestroyThrows function
// CHECK:      call virtual CT::~CT [%3] throws
// CHECK-NEXT: goto -> B2 !B4
// CHECK-NEXT: B2
// CHECK-NEXT: endlife %3

// VERIFY: lowering-verify-roots 4 objects 7 throwing 1
