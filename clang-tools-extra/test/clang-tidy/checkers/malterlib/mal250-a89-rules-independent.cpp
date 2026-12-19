// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=ALL,PHASE,ENTRIES %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs -DWITH_COLLECTION
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=ALL %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=TL %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs -DWITH_COLLECTION
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=TL %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=CALL %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs -DWITH_COLLECTION
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=CALL %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// The rules are independent: a rule's reports never depend on whether another rule is declared in the translation
// unit or has the function. Each of the eight rule sets of the engines has a report in a function that, with
// WITH_COLLECTION, also removes from a collection declared DMibActorEntries outside its phase (the phase rule has the
// function and reports it, PHASE), and in a function the phase rule doesn't have: the same reports with and without
// the collection. A `[&]` lambda kept in a local and called
// later is code that can change what it captures for every rule but the collections' (whose solve follows its body).
#include "malterlib-actor-phase.h"
#include "malterlib-not-given-back.h"
#include "malterlib-runs-in-place.h"
using namespace NMib::NConcurrency;
using namespace NMib::NContainer;

struct CD { int m_Value = 0; };
inline CD g_D;
void fg_Need(DMibStaticStorage CD *_p);
struct CPlain { int m_Value = 0; int m_Other = 0; };
struct CEntry { int m_Value = 0; };
void fg_Other();
template <typename T> void fg_UCR(T *const &_r);
CEntry *fg_Unknown();
thread_local CPlain t_X;
struct CRun { int operator () (int) const; };
template <typename F> int fg_Store(F &&_f);
template <typename F> TCFuture<int> fg_Drops(F _f);
inline CRun g_Kept;

#ifdef WITH_COLLECTION
#define DRemove mp_Items.f_Clear()
#else
#define DRemove (void)0
#endif

struct CApp : CPhaseActor
{
#ifdef WITH_COLLECTION
	DMibActorEntries(Destroy) TCMap<int, int> mp_Items;
#endif
	DMibSetInConstructor int mp_Fixed = 0;
	CApp() = default;

	// DMibStaticStorage.
	void f_Static() { CD *p = &g_D; auto fL = [&] { fg_UCR(p); }; fg_Other(); fL(); fg_Other(); fg_Need(p); DRemove; } // W
// CHECK-MESSAGES-ALL: :[[@LINE-1]]:102: warning: '_p' is declared to point to what has static storage duration (DMib{{.*}}
// CHECK-MESSAGES-PHASE: :[[@LINE-2]]:106: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)

	// DMibReturnsPart.
	int *f_Part(DMibReturnsPart() CPlain *_p) { int *p = &_p->m_Value; auto fL = [&] { fg_UCR(p); }; fg_Other(); fL(); DRemove; return p; } // W
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:117: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
// CHECK-MESSAGES-ALL: :[[@LINE-2]]:133: warning: 'f_Part' is declared to return a part of what it is given{{.*}}

	// DMibNotGivenBack.
	CPlain *f_NotGivenBack(DMibNotGivenBack CPlain *_p) { DRemove; return _p; } // W
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:56: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
// CHECK-MESSAGES-ALL: :[[@LINE-2]]:72: warning: 'f_NotGivenBack' is declared not to give back what '_p' is given{{.*}}

	// DMibSetInConstructor.
	void f_Fixed() { int *p = &mp_Fixed; auto fL = [&] { fg_UCR(p); }; fL(); DRemove; *p = 1; } // W
// CHECK-MESSAGES-ALL: :[[@LINE-1]]:19: warning: 'mp_Fixed' is declared to change only while its object is made{{.*}}
// CHECK-MESSAGES-PHASE: :[[@LINE-2]]:75: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)

#ifdef WITH_COLLECTION
	// DMibActorEntriesOf, a value rule: by its own closed list in every function (an entry captured by reference by a
	// `[&]` lambda called later is untracked, whether or not the phase rule has the function).
	DMibActorEntries(Destroy) TCMap<int, CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) CEntry *mp_pCur = nullptr;
	void f_EntryKept(DMibActorEntriesOf(mp_Pool) CEntry *_pGiven) { CEntry *p = _pGiven; auto fL = [&] { fg_UCR(p); }; fL(); mp_pCur = p; } // W
// CHECK-MESSAGES-ENTRIES: :[[@LINE-1]]:133: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibAc{{.*}}
	void f_EntryKeptRemoving(DMibActorEntriesOf(mp_Pool) CEntry *_pGiven) { CEntry *p = _pGiven; auto fL = [&] { fg_UCR(p); }; fL(); mp_pCur = p; mp_Pool.f_Clear(); } // W
// CHECK-MESSAGES-ENTRIES: :[[@LINE-1]]:141: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibAc{{.*}}
// CHECK-MESSAGES-PHASE: :[[@LINE-2]]:144: warning: 'mp_Pool' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	void f_EntryUnknown() { mp_pCur = fg_Unknown(); } // W
// CHECK-MESSAGES-ENTRIES: :[[@LINE-1]]:36: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibAc{{.*}}
	void f_EntryUnknownRemoving() { mp_pCur = fg_Unknown(); mp_Pool.f_Clear(); } // W
// CHECK-MESSAGES-ENTRIES: :[[@LINE-1]]:44: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibAc{{.*}}
// CHECK-MESSAGES-PHASE: :[[@LINE-2]]:58: warning: 'mp_Pool' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
#endif
};

// The same rules in functions no phase rule has.
void fS_Static() { CD *p = &g_D; auto fL = [&] { fg_UCR(p); }; fg_Other(); fL(); fg_Other(); fg_Need(p); } // W
// CHECK-MESSAGES-ALL: :[[@LINE-1]]:102: warning: '_p' is declared to point to what has static storage duration (DMib{{.*}}
int *fP_Part(DMibReturnsPart() CPlain *_p) { int *p = &_p->m_Value; auto fL = [&] { fg_UCR(p); }; fg_Other(); fL(); return p; } // W
// CHECK-MESSAGES-ALL: :[[@LINE-1]]:124: warning: 'fP_Part' is declared to return a part of what it is given{{.*}}

// DMibReturnsThreadLocal (malterlib-thread-local-storage).
DMibReturnsThreadLocal CPlain *fT_Other(CPlain *_p) { return _p; } // W
// CHECK-MESSAGES-TL: :[[@LINE-1]]:62: warning: 'fT_Other' is declared to return thread-local data of the thread{{.*}}

// DMibKeepsGivenFunction and DMibRunsGivenFunctionInPlace (malterlib-coroutine-lambda-call).
DMibKeepsGivenFunction TCFuture<int> fK_Dropped(CRun _f) { return fg_Drops(_f); } // W
// CHECK-MESSAGES-CALL: :[[@LINE-1]]:76: warning: 'fK_Dropped' is declared to keep the callable it is given{{.*}}
int fI_Stored(DMibRunsGivenFunctionInPlace CRun const &_f) { g_Kept = _f; return 0; } // W
// CHECK-MESSAGES-CALL: :[[@LINE-1]]:71: warning: 'fI_Stored' is declared to call the callable it is given only{{.*}}
