// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Words of a container's member function that don't agree credit nothing, whatever their order: DMibKeepsEntriesIf with another condition
// on a later declaration (R403), or on a later declaration alone, also an explicit specialization; and two that can't both be true
// (DEFINITION-2 1.5.2): DMibRemovesEntries with a word that keeps or adds, DMibAddsEntry with one that keeps, two conditions. The
// declaration is reported, and a call is what one that removes, or that declares nothing, is. W: reported, C: clean.
#include "malterlib-actor-phase.h"
#define KEEPS DMibKeepsEntries
#define ADDS DMibAddsEntry
#define REM DMibRemovesEntries
#define GIVES DMibGivesEntry
#define IF DMibKeepsEntriesIf
using namespace NMib::NConcurrency; using namespace NMib::NContainer;
template <typename T> inline constexpr bool is_int = false; template <> inline constexpr bool is_int<int> = true;
struct CE { int m_V; }; using CM = TCMap<int, CE>;
// M1: the first declaration says false, a later one true. In sight: credited, nothing reported. Only declared: reported.
struct CB_m1 : CM { IF(false) void f_Def(); IF(false) void f_Decl(); }; void fg_Take(CM &_m);
IF(true) void CB_m1::f_Def() { fg_Take(*this); } // W the two conditions disagree
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'f_Def' is declared DMibKeepsEntriesIf here with another condition than where it is first declared, so nothing is credited; give it one cond{{.*}}
void fg_G1_m1(KEEPS CB_m1 &_s) { _s.f_Def(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: '_s' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_Def' isn't declared to keep entries (DMibAddsEntry, DMibGives{{.*}}
void fg_G2_m1(KEEPS CB_m1 &_s) { _s.f_Decl(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: '_s' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_Decl' isn't declared to keep entries (DMibAddsEntry, DMibGive{{.*}}
template <typename T> struct TB_m1 : CM { IF(is_int<T>) void f_Def(); IF(is_int<T>) void f_Decl(); IF(is_int<T>) void f_Same(); };
template <typename T> IF(!is_int<T>) void TB_m1<T>::f_Def() { fg_Take(*this); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'f_Def' is declared DMibKeepsEntriesIf here with another condition than where it is first declared, so nothing is credited; give it one cond{{.*}}
template <typename T> IF(is_int<T>) void TB_m1<T>::f_Same() { } // C the same condition again
void fg_G3_m1(KEEPS TB_m1<long> &_s) { _s.f_Def(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: '_s' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_Def' isn't declared to keep entries (DMibAddsEntry, DMibGives{{.*}}
void fg_G4_m1(KEEPS TB_m1<long> &_s) { _s.f_Decl(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: '_s' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_Decl' isn't declared to keep entries (DMibAddsEntry, DMibGive{{.*}}
void fg_G5_m1(KEEPS TB_m1<int> &_s) { _s.f_Same(); } // C
void fg_G6_m1(KEEPS TB_m1<long> &_s) { _s.f_Same(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: '_s' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_Same' isn't declared to keep entries (DMibAddsEntry, DMibGive{{.*}}
struct CX_m1 { int m_x; }; struct CP_m1 : CM { void f_P(); }; KEEPS void CP_m1::f_P() { fg_Take(*this); } // C the plain word on a later declaration is credited
void fg_G7_m1(KEEPS CP_m1 &_s) { _s.f_P(); } // C
// M2: the conditional word beside DMibRemovesEntries, DMibAddsEntry: the order on the declaration decides.
struct CB_m2 : CM { IF(true) REM void f_KR(); REM IF(true) void f_RK(); KEEPS REM void p_KR(); REM KEEPS void p_RK(); IF(true) ADDS void f_KA(); ADDS IF(true) void f_AK(); KEEPS ADDS void p_KA(); ADDS KEEPS void p_AK(); IF(true) IF(false) void f_TF(); IF(false) REM void f_FR(); IF(false) ADDS void f_FA(); }; // W each of them
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'f_KR' is declared both DMibRemovesEntries and DMibKeepsEntriesIf, which can't both be true, so neither is credited; keep the one that is tr{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:65: warning: 'f_RK' is declared both DMibRemovesEntries and DMibKeepsEntriesIf, which can't both be true, so neither is credited; keep the one that is tr{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:88: warning: 'p_KR' is declared both DMibRemovesEntries and DMibKeepsEntries, which can't both be true, so neither is credited; keep the one that is true{{.*}}
// CHECK-MESSAGES: :[[@LINE-4]]:111: warning: 'p_RK' is declared both DMibRemovesEntries and DMibKeepsEntries, which can't both be true, so neither is credited; keep the one that is true{{.*}}
// CHECK-MESSAGES: :[[@LINE-5]]:138: warning: 'f_KA' is declared both DMibAddsEntry and DMibKeepsEntriesIf, which can't both be true, so neither is credited; keep the one that is true [m{{.*}}
// CHECK-MESSAGES: :[[@LINE-6]]:165: warning: 'f_AK' is declared both DMibAddsEntry and DMibKeepsEntriesIf, which can't both be true, so neither is credited; keep the one that is true [m{{.*}}
// CHECK-MESSAGES: :[[@LINE-7]]:189: warning: 'p_KA' is declared both DMibAddsEntry and DMibKeepsEntries, which can't both be true, so neither is credited; keep the one that is true [mal{{.*}}
// CHECK-MESSAGES: :[[@LINE-8]]:213: warning: 'p_AK' is declared both DMibAddsEntry and DMibKeepsEntries, which can't both be true, so neither is credited; keep the one that is true [mal{{.*}}
// CHECK-MESSAGES: :[[@LINE-9]]:245: warning: 'f_TF' is declared DMibKeepsEntriesIf with two conditions, which is a misuse: it credits nothing; give it one [malterlib-actor-phase]
// CHECK-MESSAGES: :[[@LINE-10]]:272: warning: 'f_FR' is declared both DMibRemovesEntries and DMibKeepsEntriesIf, which can't both be true, so neither is credited; keep the one that is tr{{.*}}
// CHECK-MESSAGES: :[[@LINE-11]]:300: warning: 'f_FA' is declared both DMibAddsEntry and DMibKeepsEntriesIf, which can't both be true, so neither is credited; keep the one that is true [m{{.*}}
void fg_G1_m2(KEEPS CB_m2 &_s) { _s.f_KR(); } // W declared to remove
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: '_s' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_KR' here (names rule N1a) [malte{{.*}}
void fg_G2_m2(KEEPS CB_m2 &_s) { _s.f_RK(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: '_s' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_RK' here (names rule N1a) [malte{{.*}}
void fg_G3_m2(KEEPS CB_m2 &_s) { _s.p_KR(); } // W plain twin
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: '_s' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'p_KR' here (names rule N1a) [malte{{.*}}
void fg_G4_m2(KEEPS CB_m2 &_s) { _s.p_RK(); } // W plain twin
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: '_s' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'p_RK' here (names rule N1a) [malte{{.*}}
void fg_G5_m2(KEEPS CB_m2 &_s) { _s.f_KA(); } // W declared to add
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: '_s' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_KA' isn't declared to keep entries (DMibAddsEntry, DMibGivesE{{.*}}
void fg_G6_m2(KEEPS CB_m2 &_s) { _s.f_AK(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: '_s' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_AK' isn't declared to keep entries (DMibAddsEntry, DMibGivesE{{.*}}
void fg_G7_m2(KEEPS CB_m2 &_s) { _s.p_KA(); } // W plain twin
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: '_s' is declared to keep its entries where they are (DMibKeepsEntries), but 'p_KA' isn't declared to keep entries (DMibAddsEntry, DMibGivesE{{.*}}
void fg_G8_m2(KEEPS CB_m2 &_s) { _s.p_AK(); } // W plain twin
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: '_s' is declared to keep its entries where they are (DMibKeepsEntries), but 'p_AK' isn't declared to keep entries (DMibAddsEntry, DMibGivesE{{.*}}
void fg_G9_m2(KEEPS CB_m2 &_s) { _s.f_TF(); } // W two conditions that disagree
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: '_s' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_TF' isn't declared to keep entries (DMibAddsEntry, DMibGivesE{{.*}}
void fg_Ga_m2(KEEPS CB_m2 &_s) { _s.f_FR(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: '_s' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_FR' here (names rule N1a) [malte{{.*}}
void fg_Gb_m2(KEEPS CB_m2 &_s) { _s.f_FA(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: '_s' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_FA' isn't declared to keep entries (DMibAddsEntry, DMibGivesE{{.*}}
struct CA_m2 : CPhaseActor { struct DMibEntryContainer(int) CC { int *m_p; IF(true) REM void f_KR(); KEEPS REM void p_KR(); }; DMibActorEntries(Destroy) CC mp_C; // W both
// CHECK-MESSAGES: :[[@LINE-1]]:94: warning: 'f_KR' is declared both DMibRemovesEntries and DMibKeepsEntriesIf, which can't both be true, so neither is credited; keep the one that is tr{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:117: warning: 'p_KR' is declared both DMibRemovesEntries and DMibKeepsEntries, which can't both be true, so neither is credited; keep the one that is true{{.*}}
	void f_1() { mp_C.f_KR(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'mp_C' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_KR' here without the authority of those phases on it{{.*}}
	void f_2() { mp_C.p_KR(); } // W plain twin
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'mp_C' is declared to lose entries only in Destroy, but it loses or moves entries by 'p_KR' here without the authority of those phases on it{{.*}}
};
// S1: explicit specializations of members: the word on the specialization alone, beside the plain word.
template <typename T> struct TB_s1 : CM { void f_I(); void f_P(); template <typename U> void f_TI(); template <typename U> void f_TP(); IF(true) void f_L(); template <typename U> IF(false) void f_FI(); };
template <> IF(true) void TB_s1<int>::f_I(); // W not the first declaration
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'f_I' is declared DMibKeepsEntriesIf here, but not where it is first declared, so nothing is credited; declare it so there [malterlib-actor-phase]
template <> KEEPS void TB_s1<int>::f_P(); // C the plain word is credited there
template <> template <> IF(true) void TB_s1<int>::f_TI<int>(); // W not the first declaration
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'f_TI<int>' is declared DMibKeepsEntriesIf here, but not where it is first declared, so nothing is credited; declare it so there [malterlib-{{.*}}
template <> template <> KEEPS void TB_s1<int>::f_TP<int>(); // C the plain word is credited there
template <> void TB_s1<int>::f_L(); // C
template <> template <> IF(true) void TB_s1<int>::f_FI<int>(); // W the template says false
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'f_FI<int>' is declared DMibKeepsEntriesIf here with another condition than where it is first declared, so nothing is credited; give it one {{.*}}
void fg_G1_s1(KEEPS TB_s1<int> &_s) { _s.f_I(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: '_s' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_I' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
void fg_G2_s1(KEEPS TB_s1<int> &_s) { _s.f_P(); } // C the plain word is credited there
void fg_G3_s1(KEEPS TB_s1<int> &_s) { _s.f_TI<int>(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: '_s' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_TI' isn't declared to keep entries (DMibAddsEntry, DMibGivesE{{.*}}
void fg_G4_s1(KEEPS TB_s1<int> &_s) { _s.f_TP<int>(); } // C the plain word is credited there
void fg_G5_s1(KEEPS TB_s1<int> &_s) { _s.f_L(); } // C
void fg_G6_s1(KEEPS TB_s1<int> &_s) { _s.f_FI<int>(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: '_s' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_FI' isn't declared to keep entries (DMibAddsEntry, DMibGivesE{{.*}}
struct CN : CM { template <typename U> void f_TI(U); template <typename U> void f_TP(U); }; template <> IF(true) void CN::f_TI(int); template <> KEEPS void CN::f_TP(int); // W the first of the two
// CHECK-MESSAGES: :[[@LINE-1]]:123: warning: 'f_TI<int>' is declared DMibKeepsEntriesIf here, but not where it is first declared, so nothing is credited; declare it so there [malterlib-{{.*}}
void fg_G7_s1(KEEPS CN &_s) { _s.f_TI(1); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: '_s' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_TI' isn't declared to keep entries (DMibAddsEntry, DMibGivesE{{.*}}
void fg_G8_s1(KEEPS CN &_s) { _s.f_TP(1); } // C the plain word is credited there
// Of declarations apart, and of what is no contradiction.
struct CB_r : CM { KEEPS void f_KR(); IF(true) void f_IR(); KEEPS void f_KA(); GIVES REM CE *f_GR(); REM GIVES CE *f_RG(); REM ADDS void f_RA(); KEEPS IF(true) void f_KI(); }; // W f_RA
// CHECK-MESSAGES: :[[@LINE-1]]:138: warning: 'f_RA' is declared both DMibRemovesEntries and DMibAddsEntry, which can't both be true, so neither is credited; keep the one that is true [m{{.*}}
REM void CB_r::f_KR() {} // W
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'f_KR' is declared both DMibRemovesEntries and DMibKeepsEntries, which can't both be true, so neither is credited; keep the one that is true{{.*}}
REM void CB_r::f_IR() {} // W
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'f_IR' is declared both DMibRemovesEntries and DMibKeepsEntriesIf, which can't both be true, so neither is credited; keep the one that is tr{{.*}}
ADDS void CB_r::f_KA() {} // W
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'f_KA' is declared both DMibAddsEntry and DMibKeepsEntries, which can't both be true, so neither is credited; keep the one that is true [mal{{.*}}
void fg_G1_r(KEEPS CB_r &_s) { _s.f_KR(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: '_s' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_KR' here (names rule N1a) [malte{{.*}}
void fg_G2_r(KEEPS CB_r &_s) { _s.f_IR(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: '_s' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_IR' here (names rule N1a) [malte{{.*}}
void fg_G3_r(KEEPS CB_r &_s) { _s.f_KA(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: '_s' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_KA' isn't declared to keep entries (DMibAddsEntry, DMibGivesE{{.*}}
void fg_G4_r(KEEPS CB_r &_s) { _s.f_GR(); } // W a removal, whichever is written first
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: '_s' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_GR' here (names rule N1a) [malte{{.*}}
void fg_G5_r(KEEPS CB_r &_s) { _s.f_RG(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: '_s' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_RG' here (names rule N1a) [malte{{.*}}
void fg_G6_r(KEEPS CB_r &_s) { _s.f_RA(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: '_s' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_RA' here (names rule N1a) [malte{{.*}}
void fg_G7_r(KEEPS CB_r &_s) { _s.f_KI(); } // C it keeps, and keeps where the condition holds
template <typename T> struct TB_r : CM { IF(is_int<T>) void f_Named(); IF((is_int<T>)) void f_Paren(); IF(sizeof(T) == 4 && is_int<T>) void f_Two(); };
template <typename t_C> IF(is_int<t_C>) void TB_r<t_C>::f_Named() {} // C another name for the parameter
template <typename T> IF(is_int<T>) void TB_r<T>::f_Paren() {} // W not written the same
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'f_Paren' is declared DMibKeepsEntriesIf here with another condition than where it is first declared, so nothing is credited; give it one co{{.*}}
template <typename T> IF(is_int<T> && sizeof(T) == 4) void TB_r<T>::f_Two() {} // W not written the same
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'f_Two' is declared DMibKeepsEntriesIf here with another condition than where it is first declared, so nothing is credited; give it one cond{{.*}}
void fg_G8_r(KEEPS TB_r<int> &_s) { _s.f_Named(); } // C
void fg_G9_r(KEEPS TB_r<int> &_s) { _s.f_Paren(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: '_s' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_Paren' isn't declared to keep entries (DMibAddsEntry, DMibGiv{{.*}}
void fg_Ga_r(KEEPS TB_r<int> &_s) { _s.f_Two(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: '_s' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_Two' isn't declared to keep entries (DMibAddsEntry, DMibGives{{.*}}
