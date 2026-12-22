// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -fblocks -I %S/Inputs

// DEFINITION-2 6, 2.1: every value that reaches the use is proven, also one read from a temporary on one way only: the
// temporary had its value where it was read, whatever the state at the use. One read before it is made proves nothing.
// Marks: // W wrong, // C correct.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
typedef char const *TV;
inline constexpr char gc_C = 'x';
bool fg_B();
void fg_Need(DMibStaticStorage TV _p);
struct CT { DMibStaticStorage TV m_p = &gc_C; TV m_pPlain = nullptr; };
struct CS { DMibStaticStorage TV m_p = &gc_C; ~CS(); };
struct CConverts { DMibStaticStorage operator TV () const; };
void c01() { TV v = nullptr; if (fg_B()) v = CT{}.m_p; fg_Need(v); } // C
void c02() { TV v = nullptr; if (fg_B()) v = CS{}.m_p; else v = "x"; fg_Need(v); } // C
void c03() { fg_Need(fg_B() ? nullptr : (TV)CConverts{}); } // C
void c04() { fg_Need(fg_B() ? nullptr : CT{}.m_p); } // C
void c05() { TV v = nullptr; while (fg_B()) v = CT{}.m_p; fg_Need(v); } // C
void w01(TV _p) { TV v = nullptr; if (fg_B()) v = CT{_p}.m_pPlain; fg_Need(v); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), b{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:76: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void w02(TV _p) { TV v = CT{}.m_p; if (fg_B()) v = _p; fg_Need(v); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void w03() { CT const &r = CT{r.m_p}; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), b{{.*}}
struct CLate { TV m_pPlain; DMibStaticStorage TV m_p = &gc_C; };
void w04() { TV v = nullptr; if (fg_B()) { CLate const &r = CLate{v = r.m_p, &gc_C}; (void)r; } fg_Need(v); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:105: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}

struct CE { int m_Value = 0; };
namespace NP
{
template <typename T> struct TCPool
{
	struct CIterator { T &operator * () const; CIterator &operator ++ (); bool operator != (CIterator const &) const; };
	T *f_GetFirst(); CIterator begin(); CIterator end();
};
}
struct CA : CPhaseActor
{
	DMibActorEntries(Destroy) NP::TCPool<CE> mp_Pool;
	DMibActorEntriesOf(mp_Pool) CE *mp_pCur = nullptr;
	void fp_Take(DMibActorEntriesOf(mp_Pool) CE *_p);
	void c20() { CE *p = nullptr; if (fg_B()) p = &*mp_Pool.begin(); fp_Take(p); } // C
	void c21() { CE *p = fg_B() ? &*mp_Pool.begin() : nullptr; mp_pCur = p; } // C
	void w20(CA &_o) { CE *p = nullptr; if (fg_B()) p = &*_o.mp_Pool.begin(); fp_Take(p); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:84: warning: '_p' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is {{.*}}
	void w21(CE *_p) { CE *p = nullptr; if (fg_B()) p = &*mp_Pool.begin(); else p = _p; fp_Take(p); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:94: warning: '_p' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is {{.*}}
};
