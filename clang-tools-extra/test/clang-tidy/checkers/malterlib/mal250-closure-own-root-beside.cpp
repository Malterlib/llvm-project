// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// A closure that is lowered where it runs keeps its own root (R180 (d), R223): a removal in a closure beside another one in the expression that calls it.
#include "mal250-closure-own-root-entries.h"
using CIt = CMap::CIterator; struct CState { DE CMap m_Items; }; bool fg_B(); CState &fg_AnyS(); int fg_TakeN(CMap &_m, int);
struct CW : CPhaseActor { DE CMap mp_M; TCSharedPointer<CState> mp_pSh; CState *mp_pRaw; void f_OutS(CState *&);
	PH b01(CState *_p) { f_OutS(_p); CState *q = _p; auto l = [&] {
		q->m_Items.f_Clear(); // W control: any object's
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without{{.*}}
		}; l(); }
	PH b02(CState *_p) { f_OutS(_p); CState *q = _p; auto l = [&] {
		q->m_Items.f_Clear(); // W any object's
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without{{.*}}
		return 1; };
		mp_pSh->m_Items.f_Remove(l()); // W another one's
		}
	PH b03(CState *_p) { f_OutS(_p); CState *q = _p; auto l = [&] {
		q->m_Items.f_Clear(); // W any object's
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without{{.*}}
		return 1; };
		if (l()) mp_pSh->m_Items.f_Clear(); // W a statement of its own
		}
	PH b04(CState *_p) { f_OutS(_p); CState *q = _p; auto l = [&] {
		q->m_Items.f_Clear(); // W any object's
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without{{.*}}
		return 1; };
		fg_TakeN(fg_AnyS().m_Items, l()); // W
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: 'm_Items' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer {{.*}}
		}
	void c01() { mp_pSh->m_Items.f_Remove([&] {
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here withou{{.*}}
		auto const &r = mp_pSh->m_Items; const_cast<CMap &>(r).f_Clear(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'm_Items' is declared to lose entries only in Destroy, but the const of a view of it is cast away here (names {{.*}}
		return 1; }()); // -
		}
};
struct CSt { int m_i; }; struct CK : CPhaseActor { TCMap<int, CSt> mp_L; DMibActorEntriesOf(mp_L) CSt *mp_p = nullptr; CSt *mp_pAny;
// CHECK-MESSAGES: :[[@LINE-1]]:104: warning: 'mp_p' is declared to hold entries of 'mp_L' (DMibActorEntriesOf), but 'mp_L' isn't declared to own entries (D{{.*}}
	void f01(CSt *_p) { auto l = [&] {
		mp_p = _p; // W control
		}; l(); }
	void f02(CSt *_p) { auto l = [&] {
		mp_p = _p; // W
		return 1; };
		mp_p = l() ? mp_pAny : nullptr; // W
		}
	void f03(CSt *_p) { auto l = [&](CSt *q) {
		mp_p = q; // W by the call
		return 1; };
		mp_p = l(_p) ? mp_pAny : nullptr; // W
		}
};
typedef char const *TV; inline constexpr char gc_C = 'x'; void fg_Need(DMibStaticStorage TV _p); void fg_SetTV(TV &_r); extern TV g_pAny;
void d01(TV _v) { char L = 0; auto l = [&] { TV w = _v;
	fg_Need(w); // W control
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it her{{.*}}
	}; l(); }
void d02(TV _v) { char L = 0; auto l = [&] { TV w = _v;
	fg_Need(w); // W
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it her{{.*}}
	return 1; };
	fg_Need(l() ? &L : nullptr); // W
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it her{{.*}}
	}
void d03(TV _v) { char L = 0; auto l = [&](TV w) {
	fg_Need(w); // W for the first call
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it her{{.*}}
	return 1; };
	l(_v); fg_Need(l(&gc_C) ? &L : nullptr); // W
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it her{{.*}}
	}
