// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -fblocks -I %S/Inputs

// DEFINITION-2 6.1.8, 6.2.8: a changeable view of a slot formed and stored through in one expression is used up there: of
// a conditional, the store is judged in each slot it can be (null is none), through a cast that adds or removes const in
// the slot itself. Given on, or kept, the view is reported. Marks: // W wrong, // C correct.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
struct CE { int m_Value = 0; };
namespace NP
{
template <typename T> struct TCPool { T *f_GetFirst(); };
template <typename T> struct TCPtrs { typedef T *value_type; T *&operator [] (int _i); T *const &operator [] (int _i) const; void f_Insert(T *_p); };
}
bool fg_B();
void fg_Set(CE **_pp);
struct CA : CPhaseActor
{
	DMibActorEntries(Destroy) NP::TCPool<CE> mp_Pool;
	DMibActorEntriesOf(mp_Pool) NP::TCPtrs<CE> mp_Ptrs;
	DMibActorEntriesOf(mp_Pool) CE *mp_pCur = nullptr;
	CE *mp_pPlain = nullptr;
	void c01() { *(fg_B() ? &mp_Ptrs[0] : &mp_Ptrs[1]) = mp_Pool.f_GetFirst(); } // C
	void c02() { (fg_B() ? mp_Ptrs[0] : mp_Ptrs[1]) = mp_Pool.f_GetFirst(); } // C
	void c03() { *const_cast<CE **>(&mp_Ptrs[0]) = mp_Pool.f_GetFirst(); } // C
	void c04() { *const_cast<CE **>(static_cast<CE *const *>(&mp_Ptrs[0])) = mp_Pool.f_GetFirst(); } // C
	void c05() { *(fg_B() ? &mp_Ptrs[0] : nullptr) = mp_Pool.f_GetFirst(); } // C
	void c06() { *(fg_B() ? &mp_Ptrs[0] : &mp_pCur) = mp_Pool.f_GetFirst(); } // C
	void c07() { *(fg_B() ? &mp_pCur : nullptr) = mp_Pool.f_GetFirst(); } // C
	void c08() { *(fg_B() ? &mp_Ptrs[0] : &mp_pPlain) = mp_Pool.f_GetFirst(); } // C
	void c10() { *(fg_B() ? &mp_Ptrs[0] : throw 1) = mp_Pool.f_GetFirst(); } // C
	void w01(CE *_p) { *(fg_B() ? &mp_Ptrs[0] : &mp_Ptrs[1]) = _p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is {{.*}}
	void w02(CE *_p) { (fg_B() ? mp_Ptrs[0] : mp_Ptrs[1]) = _p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is {{.*}}
	void w03(CE *_p) { *const_cast<CE **>(&mp_Ptrs[0]) = _p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is {{.*}}
	void w04(CE *_p) { *const_cast<CE **>(static_cast<CE *const *>(&mp_Ptrs[0])) = _p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is {{.*}}
	void w05(CE *_p) { *(fg_B() ? &mp_Ptrs[0] : nullptr) = _p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is {{.*}}
	void w06(CE *_p) { *(fg_B() ? &mp_Ptrs[0] : &mp_pCur) = _p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:58: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but wha{{.*}}
	void w07(CA &_o) { *(fg_B() ? &mp_Ptrs[0] : &_o.mp_Ptrs[1]) = mp_Pool.f_GetFirst(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is {{.*}}
	void w08(CA &_o) { *(fg_B() ? &mp_Ptrs[0] : &_o.mp_pCur) = mp_Pool.f_GetFirst(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but wha{{.*}}
	void w09(CA &_o) { *(fg_B() ? &_o.mp_Ptrs[0] : &mp_pCur) = mp_Pool.f_GetFirst(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is {{.*}}
	void w10() { fg_Set(fg_B() ? &mp_Ptrs[0] : &mp_Ptrs[1]); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is chang{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:46: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is chang{{.*}}
	void w11() { fg_Set(const_cast<CE **>(static_cast<CE *const *>(&mp_Ptrs[0]))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is {{.*}}
	void w12() { CE **pp = const_cast<CE **>(&mp_Ptrs[0]); *pp = nullptr; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is chang{{.*}}
	void w13(CA &_o) { *const_cast<CE **>(fg_B() ? &mp_Ptrs[0] : &_o.mp_pCur) = mp_Pool.f_GetFirst(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but wha{{.*}}
	void w14(CE *_p) { *(fg_B() ? &mp_Ptrs[0] : &mp_pPlain) = _p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is {{.*}}
	void w15(CE *_p) { *(fg_B() ? &mp_pCur : nullptr) = _p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but wha{{.*}}
};
