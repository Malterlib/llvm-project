// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=DEF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OLD %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: old}}" -- -I %S/Inputs

// Fix list 20, cause 3 (reviews/audit-entries-5): the in-place credit of a local captured by reference by a GENERIC
// closure given to a parameter declared DMibRunsGivenFunctionInPlace. Each specialization of the closure's call operator
// is a root of its own, and they share the capture: a store into it in one specialization is one into what another reads.
// The credit holds only when no other specialization stores into the capture or forms a view of it that isn't const (the
// stores of the root asking are judged as before). A by-copy capture is credited only in a closure that can't change it
// (not `mutable`): every specialization alike. Marks: // W wrong, // C correct code.
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
namespace NA45GenericCaptures
{
	struct CE { int m_V = 0; };
	extern CE g_Foreign;
	template <typename t_CValue> struct TCList { using value_type = t_CValue; t_CValue *f_Find(int _Key) { return fg_ModelResult<t_CValue *>(*this); } };
	template <typename F> void fg_Visit(DMibRunsGivenFunctionInPlace F &&_f) { _f(1); }
	template <typename F> void fg_VisitTwo(DMibRunsGivenFunctionInPlace F &&_f) { _f(1); _f(1.0); }
	template <typename F> void fg_LaterRun(F &&_f) { _f(1); _f(1.0); }
	struct CApp : NMib::NConcurrency::CPhaseActor
	{
		DMibActorEntries(Destroy) TCList<CE> mp_List;
		DMibActorEntriesOf(mp_List) CE *mp_pCur = nullptr;
		void fW1(int _K) { CE *p = mp_List.f_Find(_K); fg_VisitTwo([&](auto x) { if constexpr (sizeof(x) == 4) p = &g_Foreign; else mp_pCur = p; }); } // W
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:137: warning: 'mp_pCur' is declared to point to an entry of 'mp_List' (DMi{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:137: warning: 'mp_pCur' is declared to point to an entry of 'mp_List' (DMi{{.*}}
		void fW2(int _K) { CE *p = mp_List.f_Find(_K); fg_VisitTwo([&](auto x) { if constexpr (sizeof(x) == 8) mp_pCur = p; else p = &g_Foreign; }); } // W, the order swapped
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:116: warning: 'mp_pCur' is declared to point to an entry of 'mp_List' (DMi{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:116: warning: 'mp_pCur' is declared to point to an entry of 'mp_List' (DMi{{.*}}
		void fW3(int _K) { CE *p = mp_List.f_Find(_K); fg_VisitTwo([&](auto x) { if constexpr (sizeof(x) == 4) p = &g_Foreign; mp_pCur = p; }); } // W, the store and the read in one too
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:132: warning: 'mp_pCur' is declared to point to an entry of 'mp_List' (DMi{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:132: warning: 'mp_pCur' is declared to point to an entry of 'mp_List' (DMi{{.*}}
		void fW4(int _K) { CE *p = mp_List.f_Find(_K); fg_VisitTwo([&](auto x) { if constexpr (sizeof(x) == 4) { CE *&r = p; r = &g_Foreign; } else mp_pCur = p; }); } // W, through a reference
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:153: warning: 'mp_pCur' is declared to point to an entry of 'mp_List' (DMi{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:153: warning: 'mp_pCur' is declared to point to an entry of 'mp_List' (DMi{{.*}}
		void fW5(int _K) { CE *p = mp_List.f_Find(_K); fg_VisitTwo([&](auto x) { if constexpr (sizeof(x) == 4) ++p; else mp_pCur = p; }); } // W, stepped
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:126: warning: 'mp_pCur' is declared to point to an entry of 'mp_List' (DMi{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:126: warning: 'mp_pCur' is declared to point to an entry of 'mp_List' (DMi{{.*}}
		void fW6(int _K) { CE *p = mp_List.f_Find(_K); fg_LaterRun([this, p](auto x) mutable { if constexpr (sizeof(x) == 4) p = &g_Foreign; else mp_pCur = p; }); } // W, by copy in a mutable closure
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:151: warning: 'mp_pCur' is declared to point to an entry of 'mp_List' (DMi{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:151: warning: 'mp_pCur' is declared to point to an entry of 'mp_List' (DMi{{.*}}
		void fC1(int _K) { CE *p = mp_List.f_Find(_K); fg_VisitTwo([&](auto x) { if constexpr (sizeof(x) == 4) p = mp_List.f_Find(_K + 1); else mp_pCur = p; }); } // C, the old engine reports it: a store in another specialization isn't judged, the credit is withdrawn
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:149: warning: 'mp_pCur' is declared to point to an entry of 'mp_List' (DMi{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:149: warning: 'mp_pCur' is declared to point to an entry of 'mp_List' (DMi{{.*}}
		void fC2(int _K) { CE *p = mp_List.f_Find(_K); fg_VisitTwo([&](auto x) { if constexpr (sizeof(x) == 4) (void)p; else mp_pCur = p; }); } // C, only read in the other
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:130: warning: 'mp_pCur' is declared to point to an entry of 'mp_List' (DMi{{.*}}
		void fC3(int _K) { CE *p = mp_List.f_Find(_K); fg_Visit([&](auto) { mp_pCur = p; }); } // C, one specialization
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:81: warning: 'mp_pCur' is declared to point to an entry of 'mp_List' (DMi{{.*}}
		void fC4(int _K) { CE *p = mp_List.f_Find(_K); fg_VisitTwo([&](auto) { mp_pCur = p; }); } // C, two, neither stores
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:84: warning: 'mp_pCur' is declared to point to an entry of 'mp_List' (DMi{{.*}}
		void fC5(int _K) { CE *p = mp_List.f_Find(_K); fg_LaterRun([this, p](auto) { mp_pCur = p; }); } // C, by copy in a closure that can't change it
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:90: warning: 'mp_pCur' is declared to point to an entry of 'mp_List' (DMi{{.*}}
	};
}
