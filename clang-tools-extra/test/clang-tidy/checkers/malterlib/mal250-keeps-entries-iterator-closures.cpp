// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', KeptConstParameters: true}}" -- -fblocks -I %S/Inputs

// An iterator of a kept collection that a function gave, used in a closure: what that function did to the collection is told by
// its declaration, whether its body is in sight or not (R376): the pairs give one answer. W: reported; C: clean.
#include "malterlib-runs-in-place.h"
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency; using namespace NMib::NContainer;
#define KEEPS DMibKeepsEntries
#define ADDS DMibAddsEntry
#define REM DMibRemovesEntries
#define GIVES DMibGivesEntry
struct CE { int m_V; }; using CM = TCMap<int, CE>; bool fg_B(); template <typename F> void fg_Later(F &&_f) { } template <typename F> void fg_InP(DMibRunsGivenFunctionInPlace F &&_f) { _f(); } struct CO; template <typename T> struct DMibEntryContainer(T) TCQ { T *mp_p; REM void f_Clear(); struct DMibEntryIterator CIterator { T *m_pC; TCQ *m_pQ; REM void f_Remove(); KEEPS CIterator &operator ++ (); }; GIVES CIterator f_GetIterator(); CIterator f_ItS() { return f_GetIterator(); } CIterator f_ItD(); CIterator f_ItCS() { f_Clear(); return f_GetIterator(); } GIVES CIterator f_ItG(); CIterator f_GetIteratorS() { f_Clear(); return CIterator{mp_p, this}; } CIterator f_GetIteratorD(); }; // W a list names f_GetIteratorS and it clears: held to it in its own body
// CHECK-MESSAGES: :[[@LINE-1]]:524: warning: 'f_ItCS' is named by the options' lists as a function that keeps the entries, but its object loses entries by 'f_Clear' here, which is decla{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:615: warning: 'f_GetIteratorS' is named by the options' lists as a function that keeps the entries, but its object loses entries by 'f_Clear' here, which {{.*}}
using CQ = TCQ<CE>; struct CD : CQ { CIterator f_LS() { return f_GetIterator(); } CIterator f_LC() { f_Clear(); return f_GetIterator(); } CIterator f_LD(); };
void s1(KEEPS CQ &_q) { auto i = _q.f_ItS(); [&] { i.f_Remove(); }(); } // W in sight
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Remove' here (names rule N1a) [m{{.*}}
void s2(KEEPS CQ &_q) { auto i = _q.f_ItCS(); [&] { i.f_Remove(); }(); } // W in sight, clears
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Remove' here (names rule N1a) [m{{.*}}
void s3(KEEPS CQ &_q) { auto i = _q.f_ItD(); [&] { i.f_Remove(); }(); } // W declared
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Remove' here (names rule N1a) [m{{.*}}
void s4(KEEPS CQ &_q) { auto i = _q.f_GetIteratorS(); [&] { i.f_Remove(); }(); } // W listed, in sight, clears
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Remove' here (names rule N1a) [m{{.*}}
void s5(KEEPS CQ &_q) { auto i = _q.f_GetIteratorD(); [&] { i.f_Remove(); }(); } // W listed, declared
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Remove' here (names rule N1a) [m{{.*}}
void s6(KEEPS CD &_q) { auto i = _q.f_LS(); [&] { i.f_Remove(); }(); } // W derived, in sight
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_LS' isn't declared to keep entries (DMibAddsEntry, DMibGivesE{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:51: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Remove' here (names rule N1a) [m{{.*}}
void s7(KEEPS CD &_q) { auto i = _q.f_LC(); [&] { i.f_Remove(); }(); } // W derived, clears
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_LC' isn't declared to keep entries (DMibAddsEntry, DMibGivesE{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:51: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Remove' here (names rule N1a) [m{{.*}}
void s8(KEEPS CD &_q) { auto i = _q.f_LD(); [&] { i.f_Remove(); }(); } // W derived, declared
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_LD' isn't declared to keep entries (DMibAddsEntry, DMibGivesE{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:51: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Remove' here (names rule N1a) [m{{.*}}
void s9(KEEPS CQ &_q) { auto i = _q.f_ItG(); [&] { i.f_Remove(); }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Remove' here (names rule N1a) [m{{.*}}
void o_lateS(KEEPS CD &_q) { auto i = _q.f_ItS(); fg_Later([=]() mutable { i.f_Remove(); }); } // W out late S
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:61: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but a local that refers to it is captured here by a closure that can{{.*}}
void o_lateCS(KEEPS CD &_q) { auto i = _q.f_ItCS(); fg_Later([=]() mutable { i.f_Remove(); }); } // W out late CS
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:63: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but a local that refers to it is captured here by a closure that can{{.*}}
void o_lateD(KEEPS CD &_q) { auto i = _q.f_ItD(); fg_Later([=]() mutable { i.f_Remove(); }); } // W out late D
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:61: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but a local that refers to it is captured here by a closure that can{{.*}}
void o_lateGS(KEEPS CD &_q) { auto i = _q.f_GetIteratorS(); fg_Later([=]() mutable { i.f_Remove(); }); } // W out late GS
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:71: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but a local that refers to it is captured here by a closure that can{{.*}}
void o_lateGD(KEEPS CD &_q) { auto i = _q.f_GetIteratorD(); fg_Later([=]() mutable { i.f_Remove(); }); } // W out late GD
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:71: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but a local that refers to it is captured here by a closure that can{{.*}}
void o_lateLS(KEEPS CD &_q) { auto i = _q.f_LS(); fg_Later([=]() mutable { i.f_Remove(); }); } // W out late LS
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:61: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but a local that refers to it is captured here by a closure that can{{.*}}
void o_lateLC(KEEPS CD &_q) { auto i = _q.f_LC(); fg_Later([=]() mutable { i.f_Remove(); }); } // W out late LC
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:61: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but a local that refers to it is captured here by a closure that can{{.*}}
void o_lateLD(KEEPS CD &_q) { auto i = _q.f_LD(); fg_Later([=]() mutable { i.f_Remove(); }); } // W out late LD
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:61: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but a local that refers to it is captured here by a closure that can{{.*}}
void o_lrefS(KEEPS CD &_q) { auto i = _q.f_ItS(); fg_Later([&] { i.f_Remove(); }); } // W out lref S
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but a local that refers to it is captured here by a closure that can{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:61: warning: 'i' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stor{{.*}}
void o_lrefCS(KEEPS CD &_q) { auto i = _q.f_ItCS(); fg_Later([&] { i.f_Remove(); }); } // W out lref CS
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but a local that refers to it is captured here by a closure that can{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:63: warning: 'i' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stor{{.*}}
void o_lrefD(KEEPS CD &_q) { auto i = _q.f_ItD(); fg_Later([&] { i.f_Remove(); }); } // W out lref D
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but a local that refers to it is captured here by a closure that can{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:61: warning: 'i' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stor{{.*}}
void o_lrefGS(KEEPS CD &_q) { auto i = _q.f_GetIteratorS(); fg_Later([&] { i.f_Remove(); }); } // W out lref GS
// CHECK-MESSAGES: :[[@LINE-1]]:71: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but a local that refers to it is captured here by a closure that can{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:71: warning: 'i' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stor{{.*}}
void o_lrefGD(KEEPS CD &_q) { auto i = _q.f_GetIteratorD(); fg_Later([&] { i.f_Remove(); }); } // W out lref GD
// CHECK-MESSAGES: :[[@LINE-1]]:71: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but a local that refers to it is captured here by a closure that can{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:71: warning: 'i' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stor{{.*}}
void o_lrefLS(KEEPS CD &_q) { auto i = _q.f_LS(); fg_Later([&] { i.f_Remove(); }); } // W out lref LS
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_LS' isn't declared to keep entries (DMibAddsEntry, DMibGivesE{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:61: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but a local that refers to it is captured here by a closure that can{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:61: warning: 'i' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stor{{.*}}
void o_lrefLC(KEEPS CD &_q) { auto i = _q.f_LC(); fg_Later([&] { i.f_Remove(); }); } // W out lref LC
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_LC' isn't declared to keep entries (DMibAddsEntry, DMibGivesE{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:61: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but a local that refers to it is captured here by a closure that can{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:61: warning: 'i' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stor{{.*}}
void o_lrefLD(KEEPS CD &_q) { auto i = _q.f_LD(); fg_Later([&] { i.f_Remove(); }); } // W out lref LD
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_LD' isn't declared to keep entries (DMibAddsEntry, DMibGivesE{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:61: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but a local that refers to it is captured here by a closure that can{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:61: warning: 'i' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stor{{.*}}
void o_inpS(KEEPS CD &_q) { auto i = _q.f_ItS(); fg_InP([&] { i.f_Remove(); }); } // W out inp S
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but a local that refers to it is captured here by a closure that can{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:63: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Remove' here (names rule N1a) [m{{.*}}
void o_inpCS(KEEPS CD &_q) { auto i = _q.f_ItCS(); fg_InP([&] { i.f_Remove(); }); } // W out inp CS
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but a local that refers to it is captured here by a closure that can{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:65: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Remove' here (names rule N1a) [m{{.*}}
void o_inpD(KEEPS CD &_q) { auto i = _q.f_ItD(); fg_InP([&] { i.f_Remove(); }); } // W out inp D
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but a local that refers to it is captured here by a closure that can{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:63: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Remove' here (names rule N1a) [m{{.*}}
void o_inpGS(KEEPS CD &_q) { auto i = _q.f_GetIteratorS(); fg_InP([&] { i.f_Remove(); }); } // W out inp GS
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Remove' here (names rule N1a) [m{{.*}}
void o_inpGD(KEEPS CD &_q) { auto i = _q.f_GetIteratorD(); fg_InP([&] { i.f_Remove(); }); } // W out inp GD
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Remove' here (names rule N1a) [m{{.*}}
void o_inpLS(KEEPS CD &_q) { auto i = _q.f_LS(); fg_InP([&] { i.f_Remove(); }); } // W out inp LS
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_LS' isn't declared to keep entries (DMibAddsEntry, DMibGivesE{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:58: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but a local that refers to it is captured here by a closure that can{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:63: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Remove' here (names rule N1a) [m{{.*}}
void o_inpLC(KEEPS CD &_q) { auto i = _q.f_LC(); fg_InP([&] { i.f_Remove(); }); } // W out inp LC
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_LC' isn't declared to keep entries (DMibAddsEntry, DMibGivesE{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:58: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but a local that refers to it is captured here by a closure that can{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:63: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Remove' here (names rule N1a) [m{{.*}}
void o_inpLD(KEEPS CD &_q) { auto i = _q.f_LD(); fg_InP([&] { i.f_Remove(); }); } // W out inp LD
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_LD' isn't declared to keep entries (DMibAddsEntry, DMibGivesE{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:58: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but a local that refers to it is captured here by a closure that can{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:63: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Remove' here (names rule N1a) [m{{.*}}
void o_namedS(KEEPS CD &_q) { auto i = _q.f_ItS(); auto f = [&] { i.f_Remove(); }; f(); fg_Later(f); } // W out named S
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but a local that refers to it is captured here by a closure that can{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:62: warning: 'i' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stor{{.*}}
void o_namedCS(KEEPS CD &_q) { auto i = _q.f_ItCS(); auto f = [&] { i.f_Remove(); }; f(); fg_Later(f); } // W out named CS
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but a local that refers to it is captured here by a closure that can{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:64: warning: 'i' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stor{{.*}}
void o_namedD(KEEPS CD &_q) { auto i = _q.f_ItD(); auto f = [&] { i.f_Remove(); }; f(); fg_Later(f); } // W out named D
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but a local that refers to it is captured here by a closure that can{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:62: warning: 'i' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stor{{.*}}
void o_namedGS(KEEPS CD &_q) { auto i = _q.f_GetIteratorS(); auto f = [&] { i.f_Remove(); }; f(); fg_Later(f); } // W out named GS
// CHECK-MESSAGES: :[[@LINE-1]]:72: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but a local that refers to it is captured here by a closure that can{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:72: warning: 'i' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stor{{.*}}
void o_namedGD(KEEPS CD &_q) { auto i = _q.f_GetIteratorD(); auto f = [&] { i.f_Remove(); }; f(); fg_Later(f); } // W out named GD
// CHECK-MESSAGES: :[[@LINE-1]]:72: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but a local that refers to it is captured here by a closure that can{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:72: warning: 'i' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stor{{.*}}
void o_namedLS(KEEPS CD &_q) { auto i = _q.f_LS(); auto f = [&] { i.f_Remove(); }; f(); fg_Later(f); } // W out named LS
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_LS' isn't declared to keep entries (DMibAddsEntry, DMibGivesE{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:62: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but a local that refers to it is captured here by a closure that can{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:62: warning: 'i' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stor{{.*}}
void o_namedLC(KEEPS CD &_q) { auto i = _q.f_LC(); auto f = [&] { i.f_Remove(); }; f(); fg_Later(f); } // W out named LC
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_LC' isn't declared to keep entries (DMibAddsEntry, DMibGivesE{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:62: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but a local that refers to it is captured here by a closure that can{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:62: warning: 'i' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stor{{.*}}
void o_namedLD(KEEPS CD &_q) { auto i = _q.f_LD(); auto f = [&] { i.f_Remove(); }; f(); fg_Later(f); } // W out named LD
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_LD' isn't declared to keep entries (DMibAddsEntry, DMibGivesE{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:62: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but a local that refers to it is captured here by a closure that can{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:62: warning: 'i' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stor{{.*}}
void o_initS(KEEPS CD &_q) { fg_Later([i = _q.f_ItS()]() mutable { i.f_Remove(); }); } // W out init S
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void o_initCS(KEEPS CD &_q) { fg_Later([i = _q.f_ItCS()]() mutable { i.f_Remove(); }); } // W out init CS
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void o_initD(KEEPS CD &_q) { fg_Later([i = _q.f_ItD()]() mutable { i.f_Remove(); }); } // W out init D
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void o_initGS(KEEPS CD &_q) { fg_Later([i = _q.f_GetIteratorS()]() mutable { i.f_Remove(); }); } // W out init GS
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void o_initGD(KEEPS CD &_q) { fg_Later([i = _q.f_GetIteratorD()]() mutable { i.f_Remove(); }); } // W out init GD
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void o_initLS(KEEPS CD &_q) { fg_Later([i = _q.f_LS()]() mutable { i.f_Remove(); }); } // W out init LS
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void o_initLC(KEEPS CD &_q) { fg_Later([i = _q.f_LC()]() mutable { i.f_Remove(); }); } // W out init LC
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void o_initLD(KEEPS CD &_q) { fg_Later([i = _q.f_LD()]() mutable { i.f_Remove(); }); } // W out init LD
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void o_callS(KEEPS CD &_q) { fg_Later([&] { _q.f_ItS().f_Remove(); }); } // W out call S
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void o_callCS(KEEPS CD &_q) { fg_Later([&] { _q.f_ItCS().f_Remove(); }); } // W out call CS
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void o_callD(KEEPS CD &_q) { fg_Later([&] { _q.f_ItD().f_Remove(); }); } // W out call D
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void o_callGS(KEEPS CD &_q) { fg_Later([&] { _q.f_GetIteratorS().f_Remove(); }); } // W out call GS
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void o_callGD(KEEPS CD &_q) { fg_Later([&] { _q.f_GetIteratorD().f_Remove(); }); } // W out call GD
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void o_callLS(KEEPS CD &_q) { fg_Later([&] { _q.f_LS().f_Remove(); }); } // W out call LS
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:46: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_LS' isn't declared to keep entries (DMibAddsEntry, DMibGivesE{{.*}}
void o_callLC(KEEPS CD &_q) { fg_Later([&] { _q.f_LC().f_Remove(); }); } // W out call LC
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:46: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_LC' isn't declared to keep entries (DMibAddsEntry, DMibGivesE{{.*}}
void o_callLD(KEEPS CD &_q) { fg_Later([&] { _q.f_LD().f_Remove(); }); } // W out call LD
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:46: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_LD' isn't declared to keep entries (DMibAddsEntry, DMibGivesE{{.*}}
void o_incrS(KEEPS CD &_q) { auto i = _q.f_ItS(); fg_Later([&] { ++i; }); } // W out incr S
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but a local that refers to it is captured here by a closure that can{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:61: warning: 'i' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stor{{.*}}
void o_incrCS(KEEPS CD &_q) { auto i = _q.f_ItCS(); fg_Later([&] { ++i; }); } // W out incr CS
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but a local that refers to it is captured here by a closure that can{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:63: warning: 'i' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stor{{.*}}
void o_incrD(KEEPS CD &_q) { auto i = _q.f_ItD(); fg_Later([&] { ++i; }); } // W out incr D
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but a local that refers to it is captured here by a closure that can{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:61: warning: 'i' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stor{{.*}}
void o_incrGS(KEEPS CD &_q) { auto i = _q.f_GetIteratorS(); fg_Later([&] { ++i; }); } // W out incr GS
// CHECK-MESSAGES: :[[@LINE-1]]:71: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but a local that refers to it is captured here by a closure that can{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:71: warning: 'i' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stor{{.*}}
void o_incrGD(KEEPS CD &_q) { auto i = _q.f_GetIteratorD(); fg_Later([&] { ++i; }); } // W out incr GD
// CHECK-MESSAGES: :[[@LINE-1]]:71: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but a local that refers to it is captured here by a closure that can{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:71: warning: 'i' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stor{{.*}}
void o_incrLS(KEEPS CD &_q) { auto i = _q.f_LS(); fg_Later([&] { ++i; }); } // W out incr LS
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_LS' isn't declared to keep entries (DMibAddsEntry, DMibGivesE{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:61: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but a local that refers to it is captured here by a closure that can{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:61: warning: 'i' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stor{{.*}}
void o_incrLC(KEEPS CD &_q) { auto i = _q.f_LC(); fg_Later([&] { ++i; }); } // W out incr LC
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_LC' isn't declared to keep entries (DMibAddsEntry, DMibGivesE{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:61: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but a local that refers to it is captured here by a closure that can{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:61: warning: 'i' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stor{{.*}}
void o_incrLD(KEEPS CD &_q) { auto i = _q.f_LD(); fg_Later([&] { ++i; }); } // W out incr LD
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_LD' isn't declared to keep entries (DMibAddsEntry, DMibGivesE{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:61: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but a local that refers to it is captured here by a closure that can{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:61: warning: 'i' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stor{{.*}}
void o_copS(KEEPS CD &_q) { auto i = _q.f_ItS(); auto j = i; fg_Later([&] { j.f_Remove(); }); } // W out cop S
// CHECK-MESSAGES: :[[@LINE-1]]:72: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but a local that refers to it is captured here by a closure that can{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:72: warning: 'j' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stor{{.*}}
void o_copCS(KEEPS CD &_q) { auto i = _q.f_ItCS(); auto j = i; fg_Later([&] { j.f_Remove(); }); } // W out cop CS
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but a local that refers to it is captured here by a closure that can{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:74: warning: 'j' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stor{{.*}}
void o_copD(KEEPS CD &_q) { auto i = _q.f_ItD(); auto j = i; fg_Later([&] { j.f_Remove(); }); } // W out cop D
// CHECK-MESSAGES: :[[@LINE-1]]:72: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but a local that refers to it is captured here by a closure that can{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:72: warning: 'j' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stor{{.*}}
void o_copGS(KEEPS CD &_q) { auto i = _q.f_GetIteratorS(); auto j = i; fg_Later([&] { j.f_Remove(); }); } // W out cop GS
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but a local that refers to it is captured here by a closure that can{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:82: warning: 'j' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stor{{.*}}
void o_copGD(KEEPS CD &_q) { auto i = _q.f_GetIteratorD(); auto j = i; fg_Later([&] { j.f_Remove(); }); } // W out cop GD
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but a local that refers to it is captured here by a closure that can{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:82: warning: 'j' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stor{{.*}}
void o_copLS(KEEPS CD &_q) { auto i = _q.f_LS(); auto j = i; fg_Later([&] { j.f_Remove(); }); } // W out cop LS
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_LS' isn't declared to keep entries (DMibAddsEntry, DMibGivesE{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:72: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but a local that refers to it is captured here by a closure that can{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:72: warning: 'j' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stor{{.*}}
void o_copLC(KEEPS CD &_q) { auto i = _q.f_LC(); auto j = i; fg_Later([&] { j.f_Remove(); }); } // W out cop LC
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_LC' isn't declared to keep entries (DMibAddsEntry, DMibGivesE{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:72: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but a local that refers to it is captured here by a closure that can{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:72: warning: 'j' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stor{{.*}}
void o_copLD(KEEPS CD &_q) { auto i = _q.f_LD(); auto j = i; fg_Later([&] { j.f_Remove(); }); } // W out cop LD
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_LD' isn't declared to keep entries (DMibAddsEntry, DMibGivesE{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:72: warning: '_q' is declared to keep its entries where they are (DMibKeepsEntries), but a local that refers to it is captured here by a closure that can{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:72: warning: 'j' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stor{{.*}}
