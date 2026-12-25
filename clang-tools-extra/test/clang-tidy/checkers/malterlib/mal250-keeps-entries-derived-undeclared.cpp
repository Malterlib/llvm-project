// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -fblocks -I %S/Inputs

// DMibKeepsEntries: a member function of the object's class, or of any base of it, that isn't const and declares nothing of the entries is reported where it is called, the same whether its body is seen (R347). W: reported; C: clean.
#include "malterlib-runs-in-place.h"
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency; using namespace NMib::NContainer;
#define KEEPS DMibKeepsEntries
#ifndef DMibUnverified
#define DMibUnverified [[clang::annotate("malterlib-unverified")]]
#endif
struct CE { int m_V; }; using CM = TCMap<int, CE>;

struct CVs : TCVector<CE> { void f_In() { f_Clear(); } void f_Out(); void f_In2() { } void f_Con() const; KEEPS void f_K() { } DMibRemovesEntries void f_R(); static void fs_S(); int f_This(this CVs const &_s); };
void a01(KEEPS CVs &_v) { _v.f_In(); } // W its body removes, but that isn't asked
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: '_v' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_In' isn't declared to keep entries (DMibAddsEntry, DMibGivesE{{.*}}
void a02(KEEPS CVs &_v) { _v.f_Out(); } // W the same, only declared
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: '_v' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_Out' isn't declared to keep entries (DMibAddsEntry, DMibGives{{.*}}
void a03(KEEPS CVs &_v) { _v.f_In2(); } // W it declares nothing
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: '_v' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_In2' isn't declared to keep entries (DMibAddsEntry, DMibGives{{.*}}
void a04(KEEPS CVs &_v) { _v.f_Con(); } // C const
void a05(KEEPS CVs &_v) { _v.f_K(); } // C declared
void a06(KEEPS CVs &_v) { _v.f_R(); } // W declared to remove
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: '_v' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_R' here (names rule N1a) [malter{{.*}}
void a07(KEEPS CVs &_v) { _v.fs_S(); } // C static: it has no object
void a08(KEEPS CVs &_v) { _v.f_This(); } // C an explicit object to const
void a09(KEEPS CVs *_p) { _p->f_In(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_In' isn't declared to keep entries (DMibAddsEntry, DMibGivesE{{.*}}
void a10(KEEPS CVs &_v) { auto &r = _v; [&] { r.f_Out(); }(); } // W by a name, in a closure
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: '_v' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_Out' isn't declared to keep entries (DMibAddsEntry, DMibGives{{.*}}

// Another base, that is no container: it can have a way to the entries, by a cast, a template argument or an override, which nothing at the call tells.
struct CLog { int m_n; void f_LogS() { ++m_n; } void f_LogD(); KEEPS void f_LogK() { ++m_n; } int f_Num() const; void f_CastS(); void f_CastD(); virtual void f_Clear(); void f_CallS() { f_Clear(); } void f_CallD(); virtual void f_Vs(); void f_NameS() { f_Vs(); } };
template <typename D> struct TCr { void f_CrS() { static_cast<D &>(*this).f_Clear(); } void f_CrD(); KEEPS void f_CrK(); };
struct CD : CM, CLog, TCr<CD> { using CM::f_Clear; void f_Clear() override; void f_Vs() override { CM::f_Clear(); } }; struct CDD : CD { };
inline void CLog::f_CastS() { static_cast<CD *>(this)->CM::f_Clear(); }
void b01(KEEPS CD &_d) { _d.f_LogS(); } // W harmless, but it says nothing: declare it
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: '_d' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_LogS' isn't declared to keep entries (DMibAddsEntry, DMibGive{{.*}}
void b02(KEEPS CD &_d) { _d.f_LogD(); } // W the same, only declared
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: '_d' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_LogD' isn't declared to keep entries (DMibAddsEntry, DMibGive{{.*}}
void b03(KEEPS CD &_d) { _d.f_LogK(); } // C the twin that has the word
void b04(KEEPS CD &_d) { (void)_d.f_Num(); } // C const
void b05(KEEPS CD &_d) { _d.f_CastS(); } // W it casts its object down and clears it
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: '_d' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_CastS' isn't declared to keep entries (DMibAddsEntry, DMibGiv{{.*}}
void b06(KEEPS CD &_d) { _d.f_CastD(); } // W only declared
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: '_d' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_CastD' isn't declared to keep entries (DMibAddsEntry, DMibGiv{{.*}}
void b07(KEEPS CD &_d) { _d.f_CallS(); } // W it calls a virtual function that is overridden
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: '_d' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_CallS' isn't declared to keep entries (DMibAddsEntry, DMibGiv{{.*}}
void b08(KEEPS CD &_d) { _d.f_CallD(); } // W only declared
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: '_d' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_CallD' isn't declared to keep entries (DMibAddsEntry, DMibGiv{{.*}}
void b09(KEEPS CD &_d) { _d.f_NameS(); } // W the same by another name
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: '_d' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_NameS' isn't declared to keep entries (DMibAddsEntry, DMibGiv{{.*}}
void b10(KEEPS CD &_d) { _d.f_CrS(); } // W a base that is given the derived class
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: '_d' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_CrS' isn't declared to keep entries (DMibAddsEntry, DMibGives{{.*}}
void b11(KEEPS CD &_d) { _d.f_CrD(); } // W only declared
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: '_d' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_CrD' isn't declared to keep entries (DMibAddsEntry, DMibGives{{.*}}
void b12(KEEPS CD &_d) { _d.f_CrK(); } // C
void b13(KEEPS CDD &_d) { _d.f_LogD(); } // W two levels up
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: '_d' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_LogD' isn't declared to keep entries (DMibAddsEntry, DMibGive{{.*}}
void b14(KEEPS CD &_d) { static_cast<CLog &>(_d).f_LogD(); } // W named as that base
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: '_d' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_LogD' isn't declared to keep entries (DMibAddsEntry, DMibGive{{.*}}
void b15(KEEPS CD &_d) { _d.f_Vs(); } // W a virtual one
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: '_d' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_Vs' isn't declared to keep entries (DMibAddsEntry, DMibGivesE{{.*}}
void b16(CD &_d) { _d.f_LogD(); } // C nothing says that it keeps them

// A function that has a word is held to it in its own body, where its object is one that keeps its entries: the same rule for what it calls on it (R352). Its call is clean, in sight and only declared.
struct CW : CM { void f_HS() { f_Clear(); } void f_HD(); void f_HN() { } void f_HC() const; KEEPS void f_HK() { } DMibAddsEntry void f_HA(); DMibRemovesEntries void f_HR(); DMibReturnsPart() CW &f_Me(); static void fs_H(); int m_n;
	KEEPS void f_K() { f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'f_K' is declared DMibKeepsEntries, but its object loses entries by 'f_Clear' here, which is declared DMibRemovesEntries; one of the two dec{{.*}}
	KEEPS void f_Out(); DMibGivesEntry CE &f_G() { f_Clear(); return *f_FindEqual(1); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'f_G' is declared DMibGivesEntry, but its object loses entries by 'f_Clear' here, which is declared DMibRemovesEntries; one of the two decla{{.*}}
	DMibAddsEntry void f_A() { f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'f_A' is declared DMibAddsEntry, but its object loses entries by 'f_Clear' here, which is declared DMibRemovesEntries; one of the two declar{{.*}}
	KEEPS void f_Ok() { if (auto *p = f_FindEqual(1)) p->m_V = 1; f_HC(); } KEEPS void f_Decl(); // C
	DMibRemovesEntries void f_R() { f_Clear(); f_HD(); } // C it says so
	DMibUnverified KEEPS void f_U() { f_Clear(); f_HD(); } // C unverified
	KEEPS void f_1() { f_HS(); } // W a helper that declares nothing, in sight
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'f_1' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_HS', which it calls on it here, isn't d{{.*}}
	KEEPS void f_2() { this->f_HD(); } // W only declared
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'f_2' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_HD', which it calls on it here, isn't d{{.*}}
	KEEPS void f_3() { (*this).f_HN(); } // W harmless, but it says nothing
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'f_3' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_HN', which it calls on it here, isn't d{{.*}}
	KEEPS void f_4() { f_HK(); f_HC(); fs_H(); } // C the word, const, static
	KEEPS void f_5() { f_HR(); } // W declared to remove
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'f_5' is declared DMibKeepsEntries, but its object loses entries by 'f_HR' here, which is declared DMibRemovesEntries; one of the two declar{{.*}}
	KEEPS void f_6() { f_HA(); } // W it adds
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'f_6' is declared DMibKeepsEntries, but its object can get one more entry by 'f_HA' here; declare it DMibAddsEntry (names rule N1a) [malterl{{.*}}
	KEEPS void f_7() { (*this)[1]; } // W it can add
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'f_7' is declared DMibKeepsEntries, but its object can get one more entry by 'operator[]' here; declare it DMibAddsEntry (names rule N1a) [m{{.*}}
	DMibAddsEntry void f_8() { f_HA(); (*this)[1]; } // C
	KEEPS void f_9() { auto &r = *this; r.f_HD(); [&] { f_HD(); }(); } // W by a name, in a closure that is called there
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'f_9' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_HD', which it calls on it here, isn't d{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:54: warning: 'f_9' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_HD', which it calls on it here, isn't d{{.*}}
	KEEPS void f_10() { f_Me().f_HD(); } // W by a function that is declared to give the object
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'f_10' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_Me', which it calls on it here, isn't {{.*}}
	KEEPS void f_11(CW &_o) { _o.f_HD(); _o.f_Clear(); } // C another object
	KEEPS int f_12() { return sizeof((f_HD(), 1)); } // C never run
};
void CW::f_Out() { f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'f_Out' is declared DMibKeepsEntries, but its object loses entries by 'f_Clear' here, which is declared DMibRemovesEntries; one of the two d{{.*}}
template <typename T> struct TCW : TCMap<int, T> { void f_H(); KEEPS void f_K() { this->f_Clear(); } KEEPS void f_1() { f_H(); } }; template struct TCW<CE>; // W
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: 'f_K' is declared DMibKeepsEntries, but its object loses entries by 'f_Clear' here, which is declared DMibRemovesEntries; one of the two dec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:121: warning: 'f_1' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_H', which it calls on it here, isn't de{{.*}}
struct CBs { void f_H(); KEEPS void f_1() { f_H(); } }; struct CBd : CM, CBs { }; // W a base that is no container
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'f_1' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_H', which it calls on it here, isn't de{{.*}}
struct CBc { void f_Clear(); KEEPS void f_1() { f_Clear(); } }; // W its own f_Clear: it declares nothing
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'f_1' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_Clear', which it calls on it here, isn'{{.*}}
struct CBk { KEEPS void f_Clear(); KEEPS void f_1() { f_Clear(); } }; // C ? by its name
void d01(KEEPS CW &_d) { _d.f_K(); } // C reported in its body
void d02(KEEPS CW &_d) { _d.f_Decl(); } // C only declared
void d03(KEEPS CW &_d) { _d.f_Ok(); } // C
