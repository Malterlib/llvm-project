// RUN: %check_clang_tidy -check-suffixes=OFF -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -fblocks -I %S/Inputs
// RUN: %check_clang_tidy -check-suffixes=ON -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -fblocks -I %S/Inputs

// Whether a closure given to a local keeper stays in place is one answer for every rule (R153): the authority of a constructor
// holds in it only while the keeper stays local or is lent. (That it stays local doesn't tell that its class keeps the closure, R249.) With KeptConstParameters on a parameter to const takes it; with the
// option off only one of a function that has a body in the translation unit does (2.1.7a). The labels: with the option off, on.
#include "malterlib-actor-phase.h"
#include "malterlib-not-given-back.h"
#include "malterlib-concurrency.h"
using CMap = TCMap<int, int>;
struct CKeeper { CKeeper(); template <typename tf_F> CKeeper(DMibKeepsArgument tf_F &&_f); CKeeper(CKeeper const &); CKeeper(CKeeper &&); CKeeper &operator = (CKeeper const &); CKeeper &operator = (CKeeper &&); ~CKeeper(); void f_Merge(CKeeper const &_K); bool f_Compare(CKeeper const &_K) const; void *m_p; };
extern CKeeper g_K;
void fg_TakeConst(CKeeper const &_K);
void fg_ConstReads(CKeeper const &_K) { (void)_K; }
void fg_ConstCopies(CKeeper const &_K) { static CKeeper s_K = _K; (void)s_K; }
void fg_TakeRef(CKeeper &_K);
void fg_Block(DMibKeepsArgument void (^_f)());
CKeeper fg_Same(CKeeper const &_K); int fg_Count(CKeeper const &_K); CKeeper const *fg_Address(CKeeper const &_K); void fg_Out(CKeeper const &_K, CKeeper &o_K); void fg_OutPointer(CKeeper const &_K, CKeeper *o_pK); extern CKeeper const *g_pK; extern int g_n; extern "C" void *memcpy(void *, void const *, __SIZE_TYPE__);
void fg_TakeNotBack(DMibNotGivenBack CKeeper &_K);
void fg_TakePointer(CKeeper *_pK);
extern void (*g_pfTake)(CKeeper const &_K);
struct CPlainTaker { virtual ~CPlainTaker(); virtual void f_Take(CKeeper const &_K); virtual void f_Look(CKeeper const &_K) const; }; extern CPlainTaker *g_pPlain;
struct CTaker { virtual ~CTaker(); virtual void f_Take(CKeeper const &_K); }; struct CCopies : CTaker { void f_Take(CKeeper const &_K) override { g_K = _K; } }; extern CTaker *g_pTakes;
struct CSink { void f_Take(CKeeper const &_K); void f_Body(CKeeper const &_K) { g_K = _K; } CSink &operator << (CKeeper const &_K); CSink &operator >> (CKeeper const &_K) { g_K = _K; return *this; } }; extern CSink g_Sink;
struct CLog { CLog(CKeeper const &_K); ~CLog(); int m_n; }; struct CLogBody { CLogBody(CKeeper const &_K) { g_K = _K; } ~CLogBody(); int m_n; };
struct CLogInherits : CLog { using CLog::CLog; }; struct CLogBodyInherits : CLogBody { using CLogBody::CLogBody; };
struct C_direct_local : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_direct_local() { CKeeper K([this] { mp_M.f_Clear(); });  } // C, C
};
struct C_direct_const : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_direct_const() { CKeeper K([this] { mp_M.f_Clear(); }); fg_TakeConst(K); } // C, W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:40: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_direct_constreads : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_direct_constreads() { CKeeper K([this] { mp_M.f_Clear(); }); fg_ConstReads(K); } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:45: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:45: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_direct_constcopies : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_direct_constcopies() { CKeeper K([this] { mp_M.f_Clear(); }); fg_ConstCopies(K); } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:46: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:46: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_direct_ref : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_direct_ref() { CKeeper K([this] { mp_M.f_Clear(); }); fg_TakeRef(K); } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:38: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:38: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_direct_notback : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_direct_notback() { CKeeper K([this] { mp_M.f_Clear(); }); fg_TakeNotBack(K); } // W, W known false until 7.2.1g
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:42: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:42: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
};
struct C_direct_moved : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_direct_moved() { CKeeper K([this] { mp_M.f_Clear(); }); g_K = static_cast<CKeeper &&>(K); } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:40: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:40: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_direct_pointer : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_direct_pointer() { CKeeper K([this] { mp_M.f_Clear(); }); fg_TakePointer(&K); } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:42: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:42: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_direct_virtual : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_direct_virtual() { CKeeper K([this] { mp_M.f_Clear(); }); g_pPlain->f_Take(K); } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:42: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:42: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_direct_virtualconst : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_direct_virtualconst() { CKeeper K([this] { mp_M.f_Clear(); }); g_pPlain->f_Look(K); } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:47: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:47: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_direct_block : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_direct_block() { CKeeper K([this] { mp_M.f_Clear(); }); fg_Block(^{ K.f_Compare(K); }); } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:40: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:40: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_direct_blockreference : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_direct_blockreference() { CKeeper K([this] { mp_M.f_Clear(); }); auto &rK = K; fg_Block(^{ rK.f_Compare(rK); }); } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:49: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:49: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-3]]:92: warning: 'K' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there {{.*}}
};
struct C_direct_blockpointer : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_direct_blockpointer() { CKeeper K([this] { mp_M.f_Clear(); }); auto *pK = &K; fg_Block(^{ pK->f_Compare(*pK); }); } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:47: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:47: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-3]]:91: warning: 'K' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there {{.*}}
};
struct C_direct_outkept : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_direct_outkept() { CKeeper K([this] { mp_M.f_Clear(); }); CKeeper J; fg_Out(K, J); g_K = J; } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:42: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:42: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_direct_overridden : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_direct_overridden() { CKeeper K([this] { mp_M.f_Clear(); }); g_pTakes->f_Take(K); } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:45: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:45: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_direct_fnpointer : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_direct_fnpointer() { CKeeper K([this] { mp_M.f_Clear(); }); g_pfTake(K); } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:44: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:44: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_direct_methodconst : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_direct_methodconst() { CKeeper K([this] { mp_M.f_Clear(); }); g_Sink.f_Take(K); } // C, W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:46: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_direct_methodbody : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_direct_methodbody() { CKeeper K([this] { mp_M.f_Clear(); }); g_Sink.f_Body(K); } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:45: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:45: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_direct_operatorconst : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_direct_operatorconst() { CKeeper K([this] { mp_M.f_Clear(); }); g_Sink << K; } // C, W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:48: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_direct_operatorbody : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_direct_operatorbody() { CKeeper K([this] { mp_M.f_Clear(); }); g_Sink >> K; } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:47: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:47: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_direct_constructorconst : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_direct_constructorconst() { CKeeper K([this] { mp_M.f_Clear(); }); CLog S(K); } // C, W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:51: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_direct_constructorbody : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_direct_constructorbody() { CKeeper K([this] { mp_M.f_Clear(); }); CLogBody S(K); } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:50: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:50: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_direct_inheritedconst : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_direct_inheritedconst() { CKeeper K([this] { mp_M.f_Clear(); }); CLogInherits S(K); } // C, W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:49: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_direct_inheritedbody : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_direct_inheritedbody() { CKeeper K([this] { mp_M.f_Clear(); }); CLogBodyInherits S(K); } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:48: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:48: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_direct_resultkept : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_direct_resultkept() { CKeeper K([this] { mp_M.f_Clear(); }); g_K = fg_Same(K); } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:45: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:45: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_direct_resultdropped : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_direct_resultdropped() { CKeeper K([this] { mp_M.f_Clear(); }); (void)fg_Same(K); } // C, W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:48: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_direct_resultlocal : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_direct_resultlocal() { CKeeper K([this] { mp_M.f_Clear(); }); CKeeper J = fg_Same(K); } // C, W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:46: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_direct_resultnumber : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_direct_resultnumber() { CKeeper K([this] { mp_M.f_Clear(); }); g_n = fg_Count(K); } // C, W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:47: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_direct_resultpointer : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_direct_resultpointer() { CKeeper K([this] { mp_M.f_Clear(); }); g_pK = fg_Address(K); } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:48: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:48: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_direct_out : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_direct_out() { CKeeper K([this] { mp_M.f_Clear(); }); fg_Out(K, g_K); } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:38: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:38: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_direct_outlocal : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_direct_outlocal() { CKeeper K([this] { mp_M.f_Clear(); }); CKeeper J; fg_Out(K, J); } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:43: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:43: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_direct_outpointer : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_direct_outpointer() { CKeeper K([this] { mp_M.f_Clear(); }); fg_OutPointer(K, &g_K); } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:45: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:45: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_direct_objectchanged : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_direct_objectchanged() { CKeeper K([this] { mp_M.f_Clear(); }); g_K.f_Merge(K); } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:48: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:48: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_direct_objectconst : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_direct_objectconst() { CKeeper K([this] { mp_M.f_Clear(); }); g_K.f_Compare(K); } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:46: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:46: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_direct_copied : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_direct_copied() { CKeeper K([this] { mp_M.f_Clear(); }); memcpy((void *)&g_K, (void const *)&K, sizeof(K)); } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:41: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:41: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_direct_copiedbuiltin : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_direct_copiedbuiltin() { CKeeper K([this] { mp_M.f_Clear(); }); __builtin_memcpy((void *)&g_K, (void const *)&K, sizeof(K)); } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:48: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:48: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_one_local : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_one_local() { CKeeper K([this] { auto f = [&](CMap &_r) { _r.f_Clear(); }; f(mp_M); });  } // C, C
};
struct C_one_const : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_one_const() { CKeeper K([this] { auto f = [&](CMap &_r) { _r.f_Clear(); }; f(mp_M); }); fg_TakeConst(K); } // C, W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:62: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_one_constreads : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_one_constreads() { CKeeper K([this] { auto f = [&](CMap &_r) { _r.f_Clear(); }; f(mp_M); }); fg_ConstReads(K); } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:67: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:67: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_one_constcopies : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_one_constcopies() { CKeeper K([this] { auto f = [&](CMap &_r) { _r.f_Clear(); }; f(mp_M); }); fg_ConstCopies(K); } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:68: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:68: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_one_ref : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_one_ref() { CKeeper K([this] { auto f = [&](CMap &_r) { _r.f_Clear(); }; f(mp_M); }); fg_TakeRef(K); } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:60: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:60: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_one_notback : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_one_notback() { CKeeper K([this] { auto f = [&](CMap &_r) { _r.f_Clear(); }; f(mp_M); }); fg_TakeNotBack(K); } // W, W known false until 7.2.1g
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:64: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:64: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
};
struct C_one_moved : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_one_moved() { CKeeper K([this] { auto f = [&](CMap &_r) { _r.f_Clear(); }; f(mp_M); }); g_K = static_cast<CKeeper &&>(K); } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:62: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:62: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_one_pointer : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_one_pointer() { CKeeper K([this] { auto f = [&](CMap &_r) { _r.f_Clear(); }; f(mp_M); }); fg_TakePointer(&K); } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:64: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:64: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_one_virtual : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_one_virtual() { CKeeper K([this] { auto f = [&](CMap &_r) { _r.f_Clear(); }; f(mp_M); }); g_pPlain->f_Take(K); } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:64: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:64: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_one_virtualconst : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_one_virtualconst() { CKeeper K([this] { auto f = [&](CMap &_r) { _r.f_Clear(); }; f(mp_M); }); g_pPlain->f_Look(K); } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:69: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:69: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_one_block : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_one_block() { CKeeper K([this] { auto f = [&](CMap &_r) { _r.f_Clear(); }; f(mp_M); }); fg_Block(^{ K.f_Compare(K); }); } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:62: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:62: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_one_blockreference : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_one_blockreference() { CKeeper K([this] { auto f = [&](CMap &_r) { _r.f_Clear(); }; f(mp_M); }); auto &rK = K; fg_Block(^{ rK.f_Compare(rK); }); } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:71: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:71: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-3]]:124: warning: 'K' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there {{.*}}
};
struct C_one_blockpointer : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_one_blockpointer() { CKeeper K([this] { auto f = [&](CMap &_r) { _r.f_Clear(); }; f(mp_M); }); auto *pK = &K; fg_Block(^{ pK->f_Compare(*pK); }); } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:69: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:69: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-3]]:123: warning: 'K' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there {{.*}}
};
struct C_one_outkept : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_one_outkept() { CKeeper K([this] { auto f = [&](CMap &_r) { _r.f_Clear(); }; f(mp_M); }); CKeeper J; fg_Out(K, J); g_K = J; } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:64: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:64: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_one_overridden : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_one_overridden() { CKeeper K([this] { auto f = [&](CMap &_r) { _r.f_Clear(); }; f(mp_M); }); g_pTakes->f_Take(K); } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:67: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:67: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_one_fnpointer : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_one_fnpointer() { CKeeper K([this] { auto f = [&](CMap &_r) { _r.f_Clear(); }; f(mp_M); }); g_pfTake(K); } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:66: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:66: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_one_methodconst : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_one_methodconst() { CKeeper K([this] { auto f = [&](CMap &_r) { _r.f_Clear(); }; f(mp_M); }); g_Sink.f_Take(K); } // C, W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:68: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_one_methodbody : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_one_methodbody() { CKeeper K([this] { auto f = [&](CMap &_r) { _r.f_Clear(); }; f(mp_M); }); g_Sink.f_Body(K); } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:67: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:67: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_one_operatorconst : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_one_operatorconst() { CKeeper K([this] { auto f = [&](CMap &_r) { _r.f_Clear(); }; f(mp_M); }); g_Sink << K; } // C, W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:70: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_one_operatorbody : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_one_operatorbody() { CKeeper K([this] { auto f = [&](CMap &_r) { _r.f_Clear(); }; f(mp_M); }); g_Sink >> K; } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:69: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:69: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_one_constructorconst : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_one_constructorconst() { CKeeper K([this] { auto f = [&](CMap &_r) { _r.f_Clear(); }; f(mp_M); }); CLog S(K); } // C, W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:73: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_one_constructorbody : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_one_constructorbody() { CKeeper K([this] { auto f = [&](CMap &_r) { _r.f_Clear(); }; f(mp_M); }); CLogBody S(K); } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:72: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:72: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_one_inheritedconst : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_one_inheritedconst() { CKeeper K([this] { auto f = [&](CMap &_r) { _r.f_Clear(); }; f(mp_M); }); CLogInherits S(K); } // C, W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:71: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_one_inheritedbody : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_one_inheritedbody() { CKeeper K([this] { auto f = [&](CMap &_r) { _r.f_Clear(); }; f(mp_M); }); CLogBodyInherits S(K); } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:70: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:70: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_one_resultkept : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_one_resultkept() { CKeeper K([this] { auto f = [&](CMap &_r) { _r.f_Clear(); }; f(mp_M); }); g_K = fg_Same(K); } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:67: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:67: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_one_resultdropped : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_one_resultdropped() { CKeeper K([this] { auto f = [&](CMap &_r) { _r.f_Clear(); }; f(mp_M); }); (void)fg_Same(K); } // C, W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:70: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_one_resultlocal : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_one_resultlocal() { CKeeper K([this] { auto f = [&](CMap &_r) { _r.f_Clear(); }; f(mp_M); }); CKeeper J = fg_Same(K); } // C, W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:68: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_one_resultnumber : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_one_resultnumber() { CKeeper K([this] { auto f = [&](CMap &_r) { _r.f_Clear(); }; f(mp_M); }); g_n = fg_Count(K); } // C, W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:69: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_one_resultpointer : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_one_resultpointer() { CKeeper K([this] { auto f = [&](CMap &_r) { _r.f_Clear(); }; f(mp_M); }); g_pK = fg_Address(K); } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:70: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:70: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_one_out : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_one_out() { CKeeper K([this] { auto f = [&](CMap &_r) { _r.f_Clear(); }; f(mp_M); }); fg_Out(K, g_K); } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:60: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:60: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_one_outlocal : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_one_outlocal() { CKeeper K([this] { auto f = [&](CMap &_r) { _r.f_Clear(); }; f(mp_M); }); CKeeper J; fg_Out(K, J); } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:65: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:65: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_one_outpointer : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_one_outpointer() { CKeeper K([this] { auto f = [&](CMap &_r) { _r.f_Clear(); }; f(mp_M); }); fg_OutPointer(K, &g_K); } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:67: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:67: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_one_objectchanged : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_one_objectchanged() { CKeeper K([this] { auto f = [&](CMap &_r) { _r.f_Clear(); }; f(mp_M); }); g_K.f_Merge(K); } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:70: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:70: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_one_objectconst : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_one_objectconst() { CKeeper K([this] { auto f = [&](CMap &_r) { _r.f_Clear(); }; f(mp_M); }); g_K.f_Compare(K); } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:68: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:68: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_one_copied : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_one_copied() { CKeeper K([this] { auto f = [&](CMap &_r) { _r.f_Clear(); }; f(mp_M); }); memcpy((void *)&g_K, (void const *)&K, sizeof(K)); } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:63: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:63: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_one_copiedbuiltin : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_one_copiedbuiltin() { CKeeper K([this] { auto f = [&](CMap &_r) { _r.f_Clear(); }; f(mp_M); }); __builtin_memcpy((void *)&g_K, (void const *)&K, sizeof(K)); } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:70: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:70: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_two_local : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_two_local() { CKeeper K([this] { auto f = [&](CMap &_r) { _r.f_Clear(); }; f(mp_M); f(mp_Other); });  } // C, C
};
struct C_two_const : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_two_const() { CKeeper K([this] { auto f = [&](CMap &_r) { _r.f_Clear(); }; f(mp_M); f(mp_Other); }); fg_TakeConst(K); } // C, W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:62: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_two_constreads : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_two_constreads() { CKeeper K([this] { auto f = [&](CMap &_r) { _r.f_Clear(); }; f(mp_M); f(mp_Other); }); fg_ConstReads(K); } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:67: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:67: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_two_constcopies : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_two_constcopies() { CKeeper K([this] { auto f = [&](CMap &_r) { _r.f_Clear(); }; f(mp_M); f(mp_Other); }); fg_ConstCopies(K); } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:68: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:68: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_two_ref : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_two_ref() { CKeeper K([this] { auto f = [&](CMap &_r) { _r.f_Clear(); }; f(mp_M); f(mp_Other); }); fg_TakeRef(K); } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:60: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:60: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_two_notback : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_two_notback() { CKeeper K([this] { auto f = [&](CMap &_r) { _r.f_Clear(); }; f(mp_M); f(mp_Other); }); fg_TakeNotBack(K); } // W, W known false until 7.2.1g
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:64: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:64: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
};
struct C_two_moved : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_two_moved() { CKeeper K([this] { auto f = [&](CMap &_r) { _r.f_Clear(); }; f(mp_M); f(mp_Other); }); g_K = static_cast<CKeeper &&>(K); } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:62: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:62: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_two_pointer : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_two_pointer() { CKeeper K([this] { auto f = [&](CMap &_r) { _r.f_Clear(); }; f(mp_M); f(mp_Other); }); fg_TakePointer(&K); } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:64: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:64: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_two_virtual : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_two_virtual() { CKeeper K([this] { auto f = [&](CMap &_r) { _r.f_Clear(); }; f(mp_M); f(mp_Other); }); g_pPlain->f_Take(K); } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:64: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:64: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_two_virtualconst : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_two_virtualconst() { CKeeper K([this] { auto f = [&](CMap &_r) { _r.f_Clear(); }; f(mp_M); f(mp_Other); }); g_pPlain->f_Look(K); } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:69: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:69: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_two_block : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_two_block() { CKeeper K([this] { auto f = [&](CMap &_r) { _r.f_Clear(); }; f(mp_M); f(mp_Other); }); fg_Block(^{ K.f_Compare(K); }); } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:62: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:62: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_two_blockreference : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_two_blockreference() { CKeeper K([this] { auto f = [&](CMap &_r) { _r.f_Clear(); }; f(mp_M); f(mp_Other); }); auto &rK = K; fg_Block(^{ rK.f_Compare(rK); }); } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:71: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:71: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-3]]:137: warning: 'K' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there {{.*}}
};
struct C_two_blockpointer : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_two_blockpointer() { CKeeper K([this] { auto f = [&](CMap &_r) { _r.f_Clear(); }; f(mp_M); f(mp_Other); }); auto *pK = &K; fg_Block(^{ pK->f_Compare(*pK); }); } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:69: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:69: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-3]]:136: warning: 'K' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there {{.*}}
};
struct C_two_outkept : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_two_outkept() { CKeeper K([this] { auto f = [&](CMap &_r) { _r.f_Clear(); }; f(mp_M); f(mp_Other); }); CKeeper J; fg_Out(K, J); g_K = J; } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:64: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:64: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_two_overridden : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_two_overridden() { CKeeper K([this] { auto f = [&](CMap &_r) { _r.f_Clear(); }; f(mp_M); f(mp_Other); }); g_pTakes->f_Take(K); } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:67: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:67: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_two_fnpointer : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_two_fnpointer() { CKeeper K([this] { auto f = [&](CMap &_r) { _r.f_Clear(); }; f(mp_M); f(mp_Other); }); g_pfTake(K); } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:66: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:66: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_two_methodconst : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_two_methodconst() { CKeeper K([this] { auto f = [&](CMap &_r) { _r.f_Clear(); }; f(mp_M); f(mp_Other); }); g_Sink.f_Take(K); } // C, W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:68: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_two_methodbody : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_two_methodbody() { CKeeper K([this] { auto f = [&](CMap &_r) { _r.f_Clear(); }; f(mp_M); f(mp_Other); }); g_Sink.f_Body(K); } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:67: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:67: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_two_operatorconst : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_two_operatorconst() { CKeeper K([this] { auto f = [&](CMap &_r) { _r.f_Clear(); }; f(mp_M); f(mp_Other); }); g_Sink << K; } // C, W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:70: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_two_operatorbody : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_two_operatorbody() { CKeeper K([this] { auto f = [&](CMap &_r) { _r.f_Clear(); }; f(mp_M); f(mp_Other); }); g_Sink >> K; } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:69: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:69: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_two_constructorconst : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_two_constructorconst() { CKeeper K([this] { auto f = [&](CMap &_r) { _r.f_Clear(); }; f(mp_M); f(mp_Other); }); CLog S(K); } // C, W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:73: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_two_constructorbody : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_two_constructorbody() { CKeeper K([this] { auto f = [&](CMap &_r) { _r.f_Clear(); }; f(mp_M); f(mp_Other); }); CLogBody S(K); } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:72: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:72: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_two_inheritedconst : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_two_inheritedconst() { CKeeper K([this] { auto f = [&](CMap &_r) { _r.f_Clear(); }; f(mp_M); f(mp_Other); }); CLogInherits S(K); } // C, W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:71: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_two_inheritedbody : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_two_inheritedbody() { CKeeper K([this] { auto f = [&](CMap &_r) { _r.f_Clear(); }; f(mp_M); f(mp_Other); }); CLogBodyInherits S(K); } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:70: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:70: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_two_resultkept : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_two_resultkept() { CKeeper K([this] { auto f = [&](CMap &_r) { _r.f_Clear(); }; f(mp_M); f(mp_Other); }); g_K = fg_Same(K); } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:67: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:67: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_two_resultdropped : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_two_resultdropped() { CKeeper K([this] { auto f = [&](CMap &_r) { _r.f_Clear(); }; f(mp_M); f(mp_Other); }); (void)fg_Same(K); } // C, W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:70: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_two_resultlocal : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_two_resultlocal() { CKeeper K([this] { auto f = [&](CMap &_r) { _r.f_Clear(); }; f(mp_M); f(mp_Other); }); CKeeper J = fg_Same(K); } // C, W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:68: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_two_resultnumber : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_two_resultnumber() { CKeeper K([this] { auto f = [&](CMap &_r) { _r.f_Clear(); }; f(mp_M); f(mp_Other); }); g_n = fg_Count(K); } // C, W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:69: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_two_resultpointer : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_two_resultpointer() { CKeeper K([this] { auto f = [&](CMap &_r) { _r.f_Clear(); }; f(mp_M); f(mp_Other); }); g_pK = fg_Address(K); } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:70: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:70: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_two_out : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_two_out() { CKeeper K([this] { auto f = [&](CMap &_r) { _r.f_Clear(); }; f(mp_M); f(mp_Other); }); fg_Out(K, g_K); } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:60: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:60: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_two_outlocal : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_two_outlocal() { CKeeper K([this] { auto f = [&](CMap &_r) { _r.f_Clear(); }; f(mp_M); f(mp_Other); }); CKeeper J; fg_Out(K, J); } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:65: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:65: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_two_outpointer : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_two_outpointer() { CKeeper K([this] { auto f = [&](CMap &_r) { _r.f_Clear(); }; f(mp_M); f(mp_Other); }); fg_OutPointer(K, &g_K); } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:67: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:67: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_two_objectchanged : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_two_objectchanged() { CKeeper K([this] { auto f = [&](CMap &_r) { _r.f_Clear(); }; f(mp_M); f(mp_Other); }); g_K.f_Merge(K); } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:70: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:70: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_two_objectconst : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_two_objectconst() { CKeeper K([this] { auto f = [&](CMap &_r) { _r.f_Clear(); }; f(mp_M); f(mp_Other); }); g_K.f_Compare(K); } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:68: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:68: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_two_copied : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_two_copied() { CKeeper K([this] { auto f = [&](CMap &_r) { _r.f_Clear(); }; f(mp_M); f(mp_Other); }); memcpy((void *)&g_K, (void const *)&K, sizeof(K)); } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:63: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:63: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
struct C_two_copiedbuiltin : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M; CMap mp_Other;
	C_two_copiedbuiltin() { CKeeper K([this] { auto f = [&](CMap &_r) { _r.f_Clear(); }; f(mp_M); f(mp_Other); }); __builtin_memcpy((void *)&g_K, (void const *)&K, sizeof(K)); } // W, W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:70: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:70: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authorit{{.*}}
};
