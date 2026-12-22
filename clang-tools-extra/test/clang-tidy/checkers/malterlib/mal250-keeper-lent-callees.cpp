// RUN: %check_clang_tidy -check-suffixes=OFF -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffixes=ON -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// What a keeper is lent to: every kind of callee. With the option KeptConstParameters off and on (W|C: off|on). W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-not-given-back.h"
#include "malterlib-concurrency.h"
using CMap = TCMap<int, int>; inline int g_n;
struct CGuard { template <typename tf_F> CGuard(DMibKeepsArgument tf_F &&_f); CGuard(CGuard const &); ~CGuard(); bool f_IsSet() const; void *m_p; };
void n_Free(CGuard const &); inline void r_Free(CGuard const &_G) { g_n = _G.f_IsSet(); } inline void c_Free(CGuard const &_G) { static CGuard s_G = _G; (void)s_G; }
struct CO { void n_Mem(CGuard const &); void r_Mem(CGuard const &_G) { g_n = _G.f_IsSet(); } void c_Mem(CGuard const &_G) { static CGuard s_G = _G; (void)s_G; } static void n_Stat(CGuard const &); static void r_Stat(CGuard const &_G) { g_n = _G.f_IsSet(); } static void c_Stat(CGuard const &_G) { static CGuard s_G = _G; (void)s_G; } }; extern CO &g_O;
struct NOp { void operator << (CGuard const &); void operator () (CGuard const &); }; struct ROp { void operator << (CGuard const &_G) { g_n = _G.f_IsSet(); } void operator () (CGuard const &_G) { g_n = _G.f_IsSet(); } }; struct COp { void operator << (CGuard const &_G) { static CGuard s_G = _G; (void)s_G; } void operator () (CGuard const &_G) { static CGuard s_G = _G; (void)s_G; } }; extern NOp &g_NO; extern ROp &g_RO; extern COp &g_CO;
struct NF {}; struct RF {}; struct CF {}; void operator + (NF, CGuard const &); inline void operator + (RF, CGuard const &_G) { g_n = _G.f_IsSet(); } inline void operator + (CF, CGuard const &_G) { static CGuard s_G = _G; (void)s_G; }
struct NLog { NLog(CGuard const &); ~NLog(); int i; }; struct RLog { RLog(CGuard const &_G) { g_n = _G.f_IsSet(); } ~RLog(); int i; }; struct CLog { CLog(CGuard const &_G) { static CGuard s_G = _G; (void)s_G; } ~CLog(); int i; };
struct NRef { NRef(CGuard const &); ~NRef(); CGuard const &m_r; }; struct RRef { RRef(CGuard const &_G) : m_r(_G) {} ~RRef(); CGuard const &m_r; }; struct NInh : NLog { using NLog::NLog; }; struct CInh : CLog { using CLog::CLog; }; template <typename T> struct NTpl { NTpl(CGuard const &); ~NTpl(); }; template <typename T> struct RTpl { RTpl(CGuard const &_G) { g_n = _G.f_IsSet(); } ~RTpl(); };
// CHECK-MESSAGES-ON: :[[@LINE-1]]:111: warning: '_G' is given by reference to const, which callers trust not to be kept beyond the call, but what it designate{{.*}}
void n_Conv(NLog); void n_ConvR(NLog const &); void r_Conv(RLog); struct NTwo { NTwo(int, CGuard const &, int = 0); ~NTwo(); }; struct NMut { NMut(CGuard &); ~NMut(); }; void n_Ref(CGuard &);
struct X1 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X1() { CGuard G([this] { mp_M.f_Clear(); });  } }; // C|C direct none
struct X2 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X2() { CGuard G([this] { mp_M.f_Clear(); }); n_Free(G); } }; // C|W direct free_n
// CHECK-MESSAGES-ON: :[[@LINE-1]]:115: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X3 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X3() { CGuard G([this] { mp_M.f_Clear(); }); g_O.n_Mem(G); } }; // W|W (what a reference leads to can be of a class derived from it) direct member_n
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:115: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:115: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X4 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X4() { CGuard G([this] { mp_M.f_Clear(); }); CO::n_Stat(G); } }; // C|W direct static_n
// CHECK-MESSAGES-ON: :[[@LINE-1]]:115: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X5 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X5() { CGuard G([this] { mp_M.f_Clear(); }); g_NO << G; } }; // W|W (what a reference leads to can be of a class derived from it) direct shift_n
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:115: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:115: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X6 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X6() { CGuard G([this] { mp_M.f_Clear(); }); g_NO(G); } }; // W|W (what a reference leads to can be of a class derived from it) direct call_n
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:115: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:115: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X7 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X7() { CGuard G([this] { mp_M.f_Clear(); }); NF() + G; } }; // C|W direct freeop_n
// CHECK-MESSAGES-ON: :[[@LINE-1]]:115: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X8 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X8() { CGuard G([this] { mp_M.f_Clear(); }); NLog S(G); } }; // C|W direct ctor_n
// CHECK-MESSAGES-ON: :[[@LINE-1]]:115: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X9 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X9() { CGuard G([this] { mp_M.f_Clear(); }); NLog S{G}; } }; // C|W direct ctorbrace_n
// CHECK-MESSAGES-ON: :[[@LINE-1]]:115: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X10 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X10() { CGuard G([this] { mp_M.f_Clear(); }); NLog S = G; } }; // C|W direct ctorcopy_n
// CHECK-MESSAGES-ON: :[[@LINE-1]]:117: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X11 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X11() { CGuard G([this] { mp_M.f_Clear(); }); (void)NLog(G); } }; // C|W direct ctortemp_n
// CHECK-MESSAGES-ON: :[[@LINE-1]]:117: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X12 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X12() { CGuard G([this] { mp_M.f_Clear(); }); auto *p = new NLog(G); (void)p; } }; // C|W direct ctornew_n
// CHECK-MESSAGES-ON: :[[@LINE-1]]:117: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X13 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X13() { CGuard G([this] { mp_M.f_Clear(); }); r_Free(G); } }; // W|W direct free_r
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:117: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:117: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X14 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X14() { CGuard G([this] { mp_M.f_Clear(); }); g_O.r_Mem(G); } }; // W|W direct member_r
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:117: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:117: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X15 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X15() { CGuard G([this] { mp_M.f_Clear(); }); CO::r_Stat(G); } }; // W|W direct static_r
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:117: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:117: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X16 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X16() { CGuard G([this] { mp_M.f_Clear(); }); g_RO << G; } }; // W|W direct shift_r
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:117: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:117: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X17 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X17() { CGuard G([this] { mp_M.f_Clear(); }); g_RO(G); } }; // W|W direct call_r
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:117: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:117: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X18 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X18() { CGuard G([this] { mp_M.f_Clear(); }); RF() + G; } }; // W|W direct freeop_r
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:117: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:117: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X19 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X19() { CGuard G([this] { mp_M.f_Clear(); }); RLog S(G); } }; // W|W direct ctor_r
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:117: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:117: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X20 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X20() { CGuard G([this] { mp_M.f_Clear(); }); RLog S{G}; } }; // W|W direct ctorbrace_r
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:117: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:117: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X21 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X21() { CGuard G([this] { mp_M.f_Clear(); }); RLog S = G; } }; // W|W direct ctorcopy_r
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:117: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:117: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X22 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X22() { CGuard G([this] { mp_M.f_Clear(); }); (void)RLog(G); } }; // W|W direct ctortemp_r
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:117: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:117: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X23 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X23() { CGuard G([this] { mp_M.f_Clear(); }); auto *p = new RLog(G); (void)p; } }; // W|W direct ctornew_r
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:117: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:117: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X24 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X24() { CGuard G([this] { mp_M.f_Clear(); }); c_Free(G); } }; // W|W direct free_c
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:117: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:117: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X25 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X25() { CGuard G([this] { mp_M.f_Clear(); }); g_O.c_Mem(G); } }; // W|W direct member_c
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:117: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:117: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X26 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X26() { CGuard G([this] { mp_M.f_Clear(); }); CO::c_Stat(G); } }; // W|W direct static_c
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:117: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:117: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X27 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X27() { CGuard G([this] { mp_M.f_Clear(); }); g_CO << G; } }; // W|W direct shift_c
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:117: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:117: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X28 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X28() { CGuard G([this] { mp_M.f_Clear(); }); g_CO(G); } }; // W|W direct call_c
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:117: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:117: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X29 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X29() { CGuard G([this] { mp_M.f_Clear(); }); CF() + G; } }; // W|W direct freeop_c
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:117: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:117: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X30 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X30() { CGuard G([this] { mp_M.f_Clear(); }); CLog S(G); } }; // W|W direct ctor_c
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:117: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:117: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X31 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X31() { CGuard G([this] { mp_M.f_Clear(); }); CLog S{G}; } }; // W|W direct ctorbrace_c
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:117: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:117: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X32 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X32() { CGuard G([this] { mp_M.f_Clear(); }); CLog S = G; } }; // W|W direct ctorcopy_c
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:117: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:117: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X33 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X33() { CGuard G([this] { mp_M.f_Clear(); }); (void)CLog(G); } }; // W|W direct ctortemp_c
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:117: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:117: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X34 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X34() { CGuard G([this] { mp_M.f_Clear(); }); auto *p = new CLog(G); (void)p; } }; // W|W direct ctornew_c
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:117: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:117: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X35 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X35() { CGuard G([this] { mp_M.f_Clear(); }); NRef S(G); } }; // C|W direct ctorref_n
// CHECK-MESSAGES-ON: :[[@LINE-1]]:117: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X36 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X36() { CGuard G([this] { mp_M.f_Clear(); }); RRef S(G); } }; // W|W direct ctorref_r
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:117: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:117: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X37 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X37() { CGuard G([this] { mp_M.f_Clear(); }); NInh S(G); } }; // C|W direct inherit_n
// CHECK-MESSAGES-ON: :[[@LINE-1]]:117: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X38 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X38() { CGuard G([this] { mp_M.f_Clear(); }); CInh S(G); } }; // W|W direct inherit_c
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:117: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:117: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X39 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X39() { CGuard G([this] { mp_M.f_Clear(); }); NTpl<int> S(G); } }; // C|W direct template_n
// CHECK-MESSAGES-ON: :[[@LINE-1]]:117: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X40 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X40() { CGuard G([this] { mp_M.f_Clear(); }); RTpl<int> S(G); } }; // W|W direct template_r
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:117: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:117: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X41 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X41() { CGuard G([this] { mp_M.f_Clear(); }); n_Conv(G); } }; // C|W direct conv_n
// CHECK-MESSAGES-ON: :[[@LINE-1]]:117: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X42 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X42() { CGuard G([this] { mp_M.f_Clear(); }); n_ConvR(G); } }; // C|W direct convref_n
// CHECK-MESSAGES-ON: :[[@LINE-1]]:117: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X43 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X43() { CGuard G([this] { mp_M.f_Clear(); }); r_Conv(G); } }; // W|W direct conv_r
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:117: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:117: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X44 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X44() { CGuard G([this] { mp_M.f_Clear(); }); NTwo S(1, G); } }; // C|W direct second_n
// CHECK-MESSAGES-ON: :[[@LINE-1]]:117: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X45 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X45() { CGuard G([this] { mp_M.f_Clear(); }); NMut S(G); } }; // W|W direct mutable_n
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:117: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:117: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X46 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X46() { CGuard G([this] { mp_M.f_Clear(); }); n_Ref(G); } }; // W|W direct mutfree_n
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:117: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:117: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X47 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X47() { CGuard G([this] { mp_M.f_Clear(); }); n_Free(G); NLog S(G); } }; // C|W direct twice_n
// CHECK-MESSAGES-ON: :[[@LINE-1]]:117: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X48 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X48() { CGuard G([this] { mp_M.f_Clear(); }); NLog S(G); c_Free(G); } }; // W|W direct mixed
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:117: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:117: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X49 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X49() { CGuard G([this] { mp_M.f_Clear(); }); CGuard H = G; NLog S(H); } }; // W direct copyfirst, with the option off known false until 7.2.1g
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:117: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:117: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X50 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X50() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); });  } }; // C|C one none
struct X51 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X51() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); }); n_Free(G); } }; // C|W one free_n
// CHECK-MESSAGES-ON: :[[@LINE-1]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X52 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X52() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); }); g_O.n_Mem(G); } }; // W|W (what a reference leads to can be of a class derived from it) one member_n
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X53 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X53() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); }); CO::n_Stat(G); } }; // C|W one static_n
// CHECK-MESSAGES-ON: :[[@LINE-1]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X54 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X54() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); }); g_NO << G; } }; // W|W (what a reference leads to can be of a class derived from it) one shift_n
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X55 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X55() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); }); g_NO(G); } }; // W|W (what a reference leads to can be of a class derived from it) one call_n
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X56 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X56() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); }); NF() + G; } }; // C|W one freeop_n
// CHECK-MESSAGES-ON: :[[@LINE-1]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X57 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X57() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); }); NLog S(G); } }; // C|W one ctor_n
// CHECK-MESSAGES-ON: :[[@LINE-1]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X58 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X58() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); }); NLog S{G}; } }; // C|W one ctorbrace_n
// CHECK-MESSAGES-ON: :[[@LINE-1]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X59 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X59() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); }); NLog S = G; } }; // C|W one ctorcopy_n
// CHECK-MESSAGES-ON: :[[@LINE-1]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X60 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X60() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); }); (void)NLog(G); } }; // C|W one ctortemp_n
// CHECK-MESSAGES-ON: :[[@LINE-1]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X61 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X61() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); }); auto *p = new NLog(G); (void)p; } }; // C|W one ctornew_n
// CHECK-MESSAGES-ON: :[[@LINE-1]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X62 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X62() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); }); r_Free(G); } }; // W|W one free_r
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X63 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X63() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); }); g_O.r_Mem(G); } }; // W|W one member_r
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X64 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X64() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); }); CO::r_Stat(G); } }; // W|W one static_r
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X65 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X65() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); }); g_RO << G; } }; // W|W one shift_r
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X66 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X66() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); }); g_RO(G); } }; // W|W one call_r
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X67 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X67() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); }); RF() + G; } }; // W|W one freeop_r
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X68 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X68() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); }); RLog S(G); } }; // W|W one ctor_r
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X69 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X69() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); }); RLog S{G}; } }; // W|W one ctorbrace_r
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X70 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X70() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); }); RLog S = G; } }; // W|W one ctorcopy_r
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X71 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X71() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); }); (void)RLog(G); } }; // W|W one ctortemp_r
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X72 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X72() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); }); auto *p = new RLog(G); (void)p; } }; // W|W one ctornew_r
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X73 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X73() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); }); c_Free(G); } }; // W|W one free_c
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X74 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X74() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); }); g_O.c_Mem(G); } }; // W|W one member_c
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X75 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X75() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); }); CO::c_Stat(G); } }; // W|W one static_c
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X76 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X76() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); }); g_CO << G; } }; // W|W one shift_c
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X77 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X77() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); }); g_CO(G); } }; // W|W one call_c
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X78 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X78() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); }); CF() + G; } }; // W|W one freeop_c
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X79 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X79() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); }); CLog S(G); } }; // W|W one ctor_c
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X80 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X80() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); }); CLog S{G}; } }; // W|W one ctorbrace_c
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X81 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X81() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); }); CLog S = G; } }; // W|W one ctorcopy_c
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X82 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X82() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); }); (void)CLog(G); } }; // W|W one ctortemp_c
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X83 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X83() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); }); auto *p = new CLog(G); (void)p; } }; // W|W one ctornew_c
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X84 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X84() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); }); NRef S(G); } }; // C|W one ctorref_n
// CHECK-MESSAGES-ON: :[[@LINE-1]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X85 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X85() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); }); RRef S(G); } }; // W|W one ctorref_r
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X86 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X86() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); }); NInh S(G); } }; // C|W one inherit_n
// CHECK-MESSAGES-ON: :[[@LINE-1]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X87 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X87() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); }); CInh S(G); } }; // W|W one inherit_c
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X88 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X88() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); }); NTpl<int> S(G); } }; // C|W one template_n
// CHECK-MESSAGES-ON: :[[@LINE-1]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X89 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X89() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); }); RTpl<int> S(G); } }; // W|W one template_r
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X90 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X90() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); }); n_Conv(G); } }; // C|W one conv_n
// CHECK-MESSAGES-ON: :[[@LINE-1]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X91 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X91() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); }); n_ConvR(G); } }; // C|W one convref_n
// CHECK-MESSAGES-ON: :[[@LINE-1]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X92 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X92() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); }); r_Conv(G); } }; // W|W one conv_r
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X93 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X93() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); }); NTwo S(1, G); } }; // C|W one second_n
// CHECK-MESSAGES-ON: :[[@LINE-1]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X94 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X94() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); }); NMut S(G); } }; // W|W one mutable_n
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X95 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X95() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); }); n_Ref(G); } }; // W|W one mutfree_n
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X96 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X96() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); }); n_Free(G); NLog S(G); } }; // C|W one twice_n
// CHECK-MESSAGES-ON: :[[@LINE-1]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X97 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X97() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); }); NLog S(G); c_Free(G); } }; // W|W one mixed
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X98 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X98() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); }); CGuard H = G; NLog S(H); } }; // W one copyfirst, with the option off known false until 7.2.1g
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:141: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X99 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X99() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); f(mp_O); });  } }; // C|C two none
struct X100 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X100() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); f(mp_O); }); n_Free(G); } }; // C|W two free_n
// CHECK-MESSAGES-ON: :[[@LINE-1]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X101 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X101() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); f(mp_O); }); g_O.n_Mem(G); } }; // W|W (what a reference leads to can be of a class derived from it) two member_n
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X102 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X102() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); f(mp_O); }); CO::n_Stat(G); } }; // C|W two static_n
// CHECK-MESSAGES-ON: :[[@LINE-1]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X103 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X103() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); f(mp_O); }); g_NO << G; } }; // W|W (what a reference leads to can be of a class derived from it) two shift_n
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X104 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X104() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); f(mp_O); }); g_NO(G); } }; // W|W (what a reference leads to can be of a class derived from it) two call_n
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X105 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X105() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); f(mp_O); }); NF() + G; } }; // C|W two freeop_n
// CHECK-MESSAGES-ON: :[[@LINE-1]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X106 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X106() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); f(mp_O); }); NLog S(G); } }; // C|W two ctor_n
// CHECK-MESSAGES-ON: :[[@LINE-1]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X107 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X107() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); f(mp_O); }); NLog S{G}; } }; // C|W two ctorbrace_n
// CHECK-MESSAGES-ON: :[[@LINE-1]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X108 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X108() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); f(mp_O); }); NLog S = G; } }; // C|W two ctorcopy_n
// CHECK-MESSAGES-ON: :[[@LINE-1]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X109 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X109() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); f(mp_O); }); (void)NLog(G); } }; // C|W two ctortemp_n
// CHECK-MESSAGES-ON: :[[@LINE-1]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X110 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X110() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); f(mp_O); }); auto *p = new NLog(G); (void)p; } }; // C|W two ctornew_n
// CHECK-MESSAGES-ON: :[[@LINE-1]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X111 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X111() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); f(mp_O); }); r_Free(G); } }; // W|W two free_r
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X112 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X112() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); f(mp_O); }); g_O.r_Mem(G); } }; // W|W two member_r
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X113 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X113() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); f(mp_O); }); CO::r_Stat(G); } }; // W|W two static_r
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X114 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X114() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); f(mp_O); }); g_RO << G; } }; // W|W two shift_r
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X115 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X115() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); f(mp_O); }); g_RO(G); } }; // W|W two call_r
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X116 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X116() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); f(mp_O); }); RF() + G; } }; // W|W two freeop_r
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X117 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X117() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); f(mp_O); }); RLog S(G); } }; // W|W two ctor_r
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X118 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X118() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); f(mp_O); }); RLog S{G}; } }; // W|W two ctorbrace_r
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X119 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X119() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); f(mp_O); }); RLog S = G; } }; // W|W two ctorcopy_r
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X120 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X120() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); f(mp_O); }); (void)RLog(G); } }; // W|W two ctortemp_r
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X121 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X121() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); f(mp_O); }); auto *p = new RLog(G); (void)p; } }; // W|W two ctornew_r
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X122 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X122() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); f(mp_O); }); c_Free(G); } }; // W|W two free_c
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X123 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X123() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); f(mp_O); }); g_O.c_Mem(G); } }; // W|W two member_c
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X124 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X124() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); f(mp_O); }); CO::c_Stat(G); } }; // W|W two static_c
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X125 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X125() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); f(mp_O); }); g_CO << G; } }; // W|W two shift_c
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X126 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X126() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); f(mp_O); }); g_CO(G); } }; // W|W two call_c
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X127 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X127() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); f(mp_O); }); CF() + G; } }; // W|W two freeop_c
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X128 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X128() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); f(mp_O); }); CLog S(G); } }; // W|W two ctor_c
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X129 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X129() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); f(mp_O); }); CLog S{G}; } }; // W|W two ctorbrace_c
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X130 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X130() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); f(mp_O); }); CLog S = G; } }; // W|W two ctorcopy_c
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X131 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X131() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); f(mp_O); }); (void)CLog(G); } }; // W|W two ctortemp_c
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X132 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X132() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); f(mp_O); }); auto *p = new CLog(G); (void)p; } }; // W|W two ctornew_c
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X133 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X133() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); f(mp_O); }); NRef S(G); } }; // C|W two ctorref_n
// CHECK-MESSAGES-ON: :[[@LINE-1]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X134 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X134() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); f(mp_O); }); RRef S(G); } }; // W|W two ctorref_r
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X135 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X135() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); f(mp_O); }); NInh S(G); } }; // C|W two inherit_n
// CHECK-MESSAGES-ON: :[[@LINE-1]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X136 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X136() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); f(mp_O); }); CInh S(G); } }; // W|W two inherit_c
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X137 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X137() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); f(mp_O); }); NTpl<int> S(G); } }; // C|W two template_n
// CHECK-MESSAGES-ON: :[[@LINE-1]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X138 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X138() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); f(mp_O); }); RTpl<int> S(G); } }; // W|W two template_r
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X139 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X139() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); f(mp_O); }); n_Conv(G); } }; // C|W two conv_n
// CHECK-MESSAGES-ON: :[[@LINE-1]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X140 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X140() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); f(mp_O); }); n_ConvR(G); } }; // C|W two convref_n
// CHECK-MESSAGES-ON: :[[@LINE-1]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X141 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X141() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); f(mp_O); }); r_Conv(G); } }; // W|W two conv_r
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X142 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X142() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); f(mp_O); }); NTwo S(1, G); } }; // C|W two second_n
// CHECK-MESSAGES-ON: :[[@LINE-1]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X143 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X143() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); f(mp_O); }); NMut S(G); } }; // W|W two mutable_n
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X144 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X144() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); f(mp_O); }); n_Ref(G); } }; // W|W two mutfree_n
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X145 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X145() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); f(mp_O); }); n_Free(G); NLog S(G); } }; // C|W two twice_n
// CHECK-MESSAGES-ON: :[[@LINE-1]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X146 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X146() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); f(mp_O); }); NLog S(G); c_Free(G); } }; // W|W two mixed
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct X147 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CMap mp_O; X147() { CGuard G([this] { auto f = [&](CMap &r) { r.f_Clear(); }; f(mp_M); f(mp_O); }); CGuard H = G; NLog S(H); } }; // W two copyfirst, with the option off known false until 7.2.1g
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
