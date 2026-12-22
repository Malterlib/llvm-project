// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// The function's own storage is always allowed, in a closure in place too (5.3.9, 5.3.4): a collection that is a member of a local
// held by value, reached through a closure's parameter, its result or a pointer it captures. The same through a member, an owned
// object or another object is a removal outside the phases. In a constructor what is reached from `this` is the constructor's.
// W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
using CMap = TCMap<int, int>;
template <typename T> struct TCUniquePointer { T *m_p; TCUniquePointer(); TCUniquePointer(TCUniquePointer &&); TCUniquePointer &operator = (TCUniquePointer &&); T &operator * () const; T *operator -> () const; };
struct CHold { DMibActorEntries(Destroy) CMap m_M; };
struct CApp : NMib::NConcurrency::CActor
{
	CMap mp_Other; CHold mp_H; TCUniquePointer<CHold> mp_pH;
	void f_own_given(CHold _Given, CHold &_rOther) { auto Copy = mp_H; auto fGive = [&](auto &&_f) { _f(Copy.m_M); }; fGive([](CMap &_r) { _r.f_Clear(); }); } // C
	void f_own_repointed(CHold _Given, CHold &_rOther) { auto Copy = mp_H; CMap *pC = &mp_Other; auto fC = [&] { pC->f_Clear(); }; pC = &Copy.m_M; fC(); } // C
	void f_own_result(CHold _Given, CHold &_rOther) { auto Copy = mp_H; auto fM = [&]() -> CMap & { return Copy.m_M; }; fM().f_Clear(); } // C
	void f_own_parameter(CHold _Given, CHold &_rOther) { auto Copy = mp_H; auto fC = [&](CMap &_r) { _r.f_Clear(); }; fC(Copy.m_M); } // C
	void f_own_direct(CHold _Given, CHold &_rOther) { auto Copy = mp_H; Copy.m_M.f_Clear(); } // C
	void f_ownref_given(CHold _Given, CHold &_rOther) { auto Copy = mp_H; auto &rCopy = Copy; auto fGive = [&](auto &&_f) { _f(rCopy.m_M); }; fGive([](CMap &_r) { _r.f_Clear(); }); } // C
	void f_ownref_repointed(CHold _Given, CHold &_rOther) { auto Copy = mp_H; auto &rCopy = Copy; CMap *pC = &mp_Other; auto fC = [&] { pC->f_Clear(); }; pC = &rCopy.m_M; fC(); } // C
	void f_ownref_result(CHold _Given, CHold &_rOther) { auto Copy = mp_H; auto &rCopy = Copy; auto fM = [&]() -> CMap & { return rCopy.m_M; }; fM().f_Clear(); } // C
	void f_ownref_parameter(CHold _Given, CHold &_rOther) { auto Copy = mp_H; auto &rCopy = Copy; auto fC = [&](CMap &_r) { _r.f_Clear(); }; fC(rCopy.m_M); } // C
	void f_ownref_direct(CHold _Given, CHold &_rOther) { auto Copy = mp_H; auto &rCopy = Copy; rCopy.m_M.f_Clear(); } // C
	void f_ownparam_given(CHold _Given, CHold &_rOther) {  auto fGive = [&](auto &&_f) { _f(_Given.m_M); }; fGive([](CMap &_r) { _r.f_Clear(); }); } // C
	void f_ownparam_repointed(CHold _Given, CHold &_rOther) {  CMap *pC = &mp_Other; auto fC = [&] { pC->f_Clear(); }; pC = &_Given.m_M; fC(); } // C
	void f_ownparam_result(CHold _Given, CHold &_rOther) {  auto fM = [&]() -> CMap & { return _Given.m_M; }; fM().f_Clear(); } // C
	void f_ownparam_parameter(CHold _Given, CHold &_rOther) {  auto fC = [&](CMap &_r) { _r.f_Clear(); }; fC(_Given.m_M); } // C
	void f_ownparam_direct(CHold _Given, CHold &_rOther) {  _Given.m_M.f_Clear(); } // C
	void f_member_given(CHold _Given, CHold &_rOther) {  auto fGive = [&](auto &&_f) { _f(mp_H.m_M); }; fGive([](CMap &_r) { _r.f_Clear(); }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:123: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority{{.*}}
	void f_member_repointed(CHold _Given, CHold &_rOther) {  CMap *pC = &mp_Other; auto fC = [&] { pC->f_Clear(); }; pC = &mp_H.m_M; fC(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:97: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority{{.*}}
	void f_member_result(CHold _Given, CHold &_rOther) {  auto fM = [&]() -> CMap & { return mp_H.m_M; }; fM().f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:104: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority{{.*}}
	void f_member_parameter(CHold _Given, CHold &_rOther) {  auto fC = [&](CMap &_r) { _r.f_Clear(); }; fC(mp_H.m_M); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:85: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority{{.*}}
	void f_member_direct(CHold _Given, CHold &_rOther) {  mp_H.m_M.f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority{{.*}}
	void f_ownednamed_given(CHold _Given, CHold &_rOther) { auto &rH = *mp_pH; auto fGive = [&](auto &&_f) { _f(rH.m_M); }; fGive([](CMap &_r) { _r.f_Clear(); }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:143: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority{{.*}}
	void f_ownednamed_repointed(CHold _Given, CHold &_rOther) { auto &rH = *mp_pH; CMap *pC = &mp_Other; auto fC = [&] { pC->f_Clear(); }; pC = &rH.m_M; fC(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:119: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority{{.*}}
	void f_ownednamed_result(CHold _Given, CHold &_rOther) { auto &rH = *mp_pH; auto fM = [&]() -> CMap & { return rH.m_M; }; fM().f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:124: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority{{.*}}
	void f_ownednamed_parameter(CHold _Given, CHold &_rOther) { auto &rH = *mp_pH; auto fC = [&](CMap &_r) { _r.f_Clear(); }; fC(rH.m_M); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:107: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority{{.*}}
	void f_ownednamed_direct(CHold _Given, CHold &_rOther) { auto &rH = *mp_pH; rH.m_M.f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority{{.*}}
	void f_other_given(CHold _Given, CHold &_rOther) {  auto fGive = [&](auto &&_f) { _f(_rOther.m_M); }; fGive([](CMap &_r) { _r.f_Clear(); }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:125: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority{{.*}}
	void f_other_repointed(CHold _Given, CHold &_rOther) {  CMap *pC = &mp_Other; auto fC = [&] { pC->f_Clear(); }; pC = &_rOther.m_M; fC(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:96: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority{{.*}}
	void f_other_result(CHold _Given, CHold &_rOther) {  auto fM = [&]() -> CMap & { return _rOther.m_M; }; fM().f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:106: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority{{.*}}
	void f_other_parameter(CHold _Given, CHold &_rOther) {  auto fC = [&](CMap &_r) { _r.f_Clear(); }; fC(_rOther.m_M); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:84: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority{{.*}}
	void f_other_direct(CHold _Given, CHold &_rOther) {  _rOther.m_M.f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority{{.*}}
};
struct CMade : NMib::NConcurrency::CActor
{
	CMap mp_Other; CHold mp_H; TCUniquePointer<CHold> mp_pH;
	CMade(int (&)[48], CHold _Given, CHold &_rOther) { auto Copy = mp_H; auto fGive = [&](auto &&_f) { _f(Copy.m_M); }; fGive([](CMap &_r) { _r.f_Clear(); }); } // C own_given
	CMade(int (&)[49], CHold _Given, CHold &_rOther) { auto Copy = mp_H; CMap *pC = &mp_Other; auto fC = [&] { pC->f_Clear(); }; pC = &Copy.m_M; fC(); } // C own_repointed
	CMade(int (&)[50], CHold _Given, CHold &_rOther) { auto Copy = mp_H; auto fM = [&]() -> CMap & { return Copy.m_M; }; fM().f_Clear(); } // C own_result
	CMade(int (&)[51], CHold _Given, CHold &_rOther) { auto Copy = mp_H; auto fC = [&](CMap &_r) { _r.f_Clear(); }; fC(Copy.m_M); } // C own_parameter
	CMade(int (&)[52], CHold _Given, CHold &_rOther) { auto Copy = mp_H; Copy.m_M.f_Clear(); } // C own_direct
	CMade(int (&)[53], CHold _Given, CHold &_rOther) { auto Copy = mp_H; auto &rCopy = Copy; auto fGive = [&](auto &&_f) { _f(rCopy.m_M); }; fGive([](CMap &_r) { _r.f_Clear(); }); } // C ownref_given
	CMade(int (&)[54], CHold _Given, CHold &_rOther) { auto Copy = mp_H; auto &rCopy = Copy; CMap *pC = &mp_Other; auto fC = [&] { pC->f_Clear(); }; pC = &rCopy.m_M; fC(); } // C ownref_repointed
	CMade(int (&)[55], CHold _Given, CHold &_rOther) { auto Copy = mp_H; auto &rCopy = Copy; auto fM = [&]() -> CMap & { return rCopy.m_M; }; fM().f_Clear(); } // C ownref_result
	CMade(int (&)[56], CHold _Given, CHold &_rOther) { auto Copy = mp_H; auto &rCopy = Copy; auto fC = [&](CMap &_r) { _r.f_Clear(); }; fC(rCopy.m_M); } // C ownref_parameter
	CMade(int (&)[57], CHold _Given, CHold &_rOther) { auto Copy = mp_H; auto &rCopy = Copy; rCopy.m_M.f_Clear(); } // C ownref_direct
	CMade(int (&)[58], CHold _Given, CHold &_rOther) {  auto fGive = [&](auto &&_f) { _f(_Given.m_M); }; fGive([](CMap &_r) { _r.f_Clear(); }); } // C ownparam_given
	CMade(int (&)[59], CHold _Given, CHold &_rOther) {  CMap *pC = &mp_Other; auto fC = [&] { pC->f_Clear(); }; pC = &_Given.m_M; fC(); } // C ownparam_repointed
	CMade(int (&)[60], CHold _Given, CHold &_rOther) {  auto fM = [&]() -> CMap & { return _Given.m_M; }; fM().f_Clear(); } // C ownparam_result
	CMade(int (&)[61], CHold _Given, CHold &_rOther) {  auto fC = [&](CMap &_r) { _r.f_Clear(); }; fC(_Given.m_M); } // C ownparam_parameter
	CMade(int (&)[62], CHold _Given, CHold &_rOther) {  _Given.m_M.f_Clear(); } // C ownparam_direct
	CMade(int (&)[63], CHold _Given, CHold &_rOther) {  auto fGive = [&](auto &&_f) { _f(mp_H.m_M); }; fGive([](CMap &_r) { _r.f_Clear(); }); } // C member_given
	CMade(int (&)[64], CHold _Given, CHold &_rOther) {  CMap *pC = &mp_Other; auto fC = [&] { pC->f_Clear(); }; pC = &mp_H.m_M; fC(); } // C member_repointed
	CMade(int (&)[65], CHold _Given, CHold &_rOther) {  auto fM = [&]() -> CMap & { return mp_H.m_M; }; fM().f_Clear(); } // C member_result
	CMade(int (&)[66], CHold _Given, CHold &_rOther) {  auto fC = [&](CMap &_r) { _r.f_Clear(); }; fC(mp_H.m_M); } // C member_parameter
	CMade(int (&)[67], CHold _Given, CHold &_rOther) {  mp_H.m_M.f_Clear(); } // C member_direct
	CMade(int (&)[68], CHold _Given, CHold &_rOther) { auto &rH = *mp_pH; auto fGive = [&](auto &&_f) { _f(rH.m_M); }; fGive([](CMap &_r) { _r.f_Clear(); }); } // C ownednamed_given
	CMade(int (&)[69], CHold _Given, CHold &_rOther) { auto &rH = *mp_pH; CMap *pC = &mp_Other; auto fC = [&] { pC->f_Clear(); }; pC = &rH.m_M; fC(); } // C ownednamed_repointed
	CMade(int (&)[70], CHold _Given, CHold &_rOther) { auto &rH = *mp_pH; auto fM = [&]() -> CMap & { return rH.m_M; }; fM().f_Clear(); } // C ownednamed_result
	CMade(int (&)[71], CHold _Given, CHold &_rOther) { auto &rH = *mp_pH; auto fC = [&](CMap &_r) { _r.f_Clear(); }; fC(rH.m_M); } // C ownednamed_parameter
	CMade(int (&)[72], CHold _Given, CHold &_rOther) { auto &rH = *mp_pH; rH.m_M.f_Clear(); } // C ownednamed_direct
	CMade(int (&)[73], CHold _Given, CHold &_rOther) {  auto fGive = [&](auto &&_f) { _f(_rOther.m_M); }; fGive([](CMap &_r) { _r.f_Clear(); }); } // W other_given
// CHECK-MESSAGES: :[[@LINE-1]]:125: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority{{.*}}
	CMade(int (&)[74], CHold _Given, CHold &_rOther) {  CMap *pC = &mp_Other; auto fC = [&] { pC->f_Clear(); }; pC = &_rOther.m_M; fC(); } // W other_repointed
// CHECK-MESSAGES: :[[@LINE-1]]:92: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority{{.*}}
	CMade(int (&)[75], CHold _Given, CHold &_rOther) {  auto fM = [&]() -> CMap & { return _rOther.m_M; }; fM().f_Clear(); } // W other_result
// CHECK-MESSAGES: :[[@LINE-1]]:105: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority{{.*}}
	CMade(int (&)[76], CHold _Given, CHold &_rOther) {  auto fC = [&](CMap &_r) { _r.f_Clear(); }; fC(_rOther.m_M); } // W other_parameter
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority{{.*}}
	CMade(int (&)[77], CHold _Given, CHold &_rOther) {  _rOther.m_M.f_Clear(); } // W other_direct
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority{{.*}}
};
