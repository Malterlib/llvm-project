// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// Fix list 7 of Assignment 39: the check's walks enter each expression once in a declaration's code, a type without
// a location once in each state, a parameter once: nodes that are children of several (an awaited operand is the
// co_await's operand and inside its awaiter; a default argument's expression is in each use; a type names others as a
// DAG; a lambda's parameters are met from its expression and its type) nested 60 deep used to take exponential time.
// Each cast is reported once.
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Id(int _Value);
int const *fg_P();
int *fg_Q();
TCFuture<int> fg_IdP(int *_p);
TCFuture<int> fg_NestedAwaits() { co_return co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_IdP(const_cast<int *>(fg_P())))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))); }
// CHECK-MESSAGES: :[[@LINE-1]]:961: warning: const is taken away here from what 'fg_P' returns, which isn't declared to be a part of wh{{.*}}
int *fg_NestedConditionals() { return (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: const_cast<int *>(fg_P()))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))); }
// CHECK-MESSAGES: :[[@LINE-1]]:699: warning: const is taken away here from what 'fg_P' returns, which isn't declared to be a part of wh{{.*}}
int fg_Chain0(int *_p = const_cast<int *>(fg_P()));
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: const is taken away here from what 'fg_P' returns, which isn't declared to be a part of wh{{.*}}
int fg_Chain1(int = fg_Chain0() + fg_Chain0());
int fg_Chain2(int = fg_Chain1() + fg_Chain1());
int fg_Chain3(int = fg_Chain2() + fg_Chain2());
int fg_Chain4(int = fg_Chain3() + fg_Chain3());
int fg_Chain5(int = fg_Chain4() + fg_Chain4());
int fg_Chain6(int = fg_Chain5() + fg_Chain5());
int fg_Chain7(int = fg_Chain6() + fg_Chain6());
int fg_Chain8(int = fg_Chain7() + fg_Chain7());
int fg_Chain9(int = fg_Chain8() + fg_Chain8());
int fg_Chain10(int = fg_Chain9() + fg_Chain9());
int fg_Chain11(int = fg_Chain10() + fg_Chain10());
int fg_Chain12(int = fg_Chain11() + fg_Chain11());
int fg_Chain13(int = fg_Chain12() + fg_Chain12());
int fg_Chain14(int = fg_Chain13() + fg_Chain13());
int fg_Chain15(int = fg_Chain14() + fg_Chain14());
int fg_Chain16(int = fg_Chain15() + fg_Chain15());
int fg_Chain17(int = fg_Chain16() + fg_Chain16());
int fg_Chain18(int = fg_Chain17() + fg_Chain17());
int fg_Chain19(int = fg_Chain18() + fg_Chain18());
int fg_Chain20(int = fg_Chain19() + fg_Chain19());
int fg_Chain21(int = fg_Chain20() + fg_Chain20());
int fg_Chain22(int = fg_Chain21() + fg_Chain21());
int fg_Chain23(int = fg_Chain22() + fg_Chain22());
int fg_Chain24(int = fg_Chain23() + fg_Chain23());
int fg_Chain25(int = fg_Chain24() + fg_Chain24());
int fg_Chain26(int = fg_Chain25() + fg_Chain25());
int fg_Chain27(int = fg_Chain26() + fg_Chain26());
int fg_Chain28(int = fg_Chain27() + fg_Chain27());
int fg_Chain29(int = fg_Chain28() + fg_Chain28());
int fg_Chain30(int = fg_Chain29() + fg_Chain29());
int fg_Chain31(int = fg_Chain30() + fg_Chain30());
int fg_Chain32(int = fg_Chain31() + fg_Chain31());
int fg_Chain33(int = fg_Chain32() + fg_Chain32());
int fg_Chain34(int = fg_Chain33() + fg_Chain33());
int fg_Chain35(int = fg_Chain34() + fg_Chain34());
int fg_Chain36(int = fg_Chain35() + fg_Chain35());
int fg_Chain37(int = fg_Chain36() + fg_Chain36());
int fg_Chain38(int = fg_Chain37() + fg_Chain37());
int fg_Chain39(int = fg_Chain38() + fg_Chain38());
int fg_Chain40(int = fg_Chain39() + fg_Chain39());
int fg_UseChain() { return fg_Chain40(); }
int *fg_NestedLambdaDefaults() { return [](int *_p = [](int *_p = [](int *_p = [](int *_p = [](int *_p = [](int *_p = [](int *_p = [](int *_p = [](int *_p = [](int *_p = [](int *_p = [](int *_p = const_cast<int *>(fg_P())) { return _p; }(nullptr)) { return _p; }(nullptr)) { return _p; }(nullptr)) { return _p; }(nullptr)) { return _p; }(nullptr)) { return _p; }(nullptr)) { return _p; }(nullptr)) { return _p; }(nullptr)) { return _p; }(nullptr)) { return _p; }(nullptr)) { return _p; }(nullptr)) { return _p; }(nullptr); }
// CHECK-MESSAGES: :[[@LINE-1]]:197: warning: const is taken away here from what 'fg_P' returns, which isn't declared to be a part of wh{{.*}}
using FLeft0 = void (*)();
using FLeft1 = FLeft0 (*)(FLeft0, FLeft0);
using FLeft2 = FLeft1 (*)(FLeft1, FLeft1);
using FLeft3 = FLeft2 (*)(FLeft2, FLeft2);
using FLeft4 = FLeft3 (*)(FLeft3, FLeft3);
using FLeft5 = FLeft4 (*)(FLeft4, FLeft4);
using FLeft6 = FLeft5 (*)(FLeft5, FLeft5);
using FLeft7 = FLeft6 (*)(FLeft6, FLeft6);
using FLeft8 = FLeft7 (*)(FLeft7, FLeft7);
using FLeft9 = FLeft8 (*)(FLeft8, FLeft8);
using FLeft10 = FLeft9 (*)(FLeft9, FLeft9);
using FLeft11 = FLeft10 (*)(FLeft10, FLeft10);
using FLeft12 = FLeft11 (*)(FLeft11, FLeft11);
using FLeft13 = FLeft12 (*)(FLeft12, FLeft12);
using FLeft14 = FLeft13 (*)(FLeft13, FLeft13);
using FLeft15 = FLeft14 (*)(FLeft14, FLeft14);
using FLeft16 = FLeft15 (*)(FLeft15, FLeft15);
using FLeft17 = FLeft16 (*)(FLeft16, FLeft16);
using FLeft18 = FLeft17 (*)(FLeft17, FLeft17);
using FLeft19 = FLeft18 (*)(FLeft18, FLeft18);
using FLeft20 = FLeft19 (*)(FLeft19, FLeft19);
using FLeft21 = FLeft20 (*)(FLeft20, FLeft20);
using FLeft22 = FLeft21 (*)(FLeft21, FLeft21);
using FLeft23 = FLeft22 (*)(FLeft22, FLeft22);
using FLeft24 = FLeft23 (*)(FLeft23, FLeft23);
using FLeft25 = FLeft24 (*)(FLeft24, FLeft24);
using FLeft26 = FLeft25 (*)(FLeft25, FLeft25);
using FLeft27 = FLeft26 (*)(FLeft26, FLeft26);
using FLeft28 = FLeft27 (*)(FLeft27, FLeft27);
using FLeft29 = FLeft28 (*)(FLeft28, FLeft28);
using FLeft30 = FLeft29 (*)(FLeft29, FLeft29);
using FLeft31 = FLeft30 (*)(FLeft30, FLeft30);
using FLeft32 = FLeft31 (*)(FLeft31, FLeft31);
using FLeft33 = FLeft32 (*)(FLeft32, FLeft32);
using FLeft34 = FLeft33 (*)(FLeft33, FLeft33);
using FLeft35 = FLeft34 (*)(FLeft34, FLeft34);
using FLeft36 = FLeft35 (*)(FLeft35, FLeft35);
using FLeft37 = FLeft36 (*)(FLeft36, FLeft36);
using FLeft38 = FLeft37 (*)(FLeft37, FLeft37);
using FLeft39 = FLeft38 (*)(FLeft38, FLeft38);
using FLeft40 = FLeft39 (*)(FLeft39, FLeft39);
template <typename F> void fg_Take(F _f) { (void)const_cast<int *>(fg_P()); }
void fg_UseType() { fg_Take(FLeft40{}); }

// Fix list 9 of Assignment 40: a declaration other than a local variable is judged once in the translation unit. A
// lambda in a subtree reachable from several parents (a default argument's expression from every call using it, a
// default member initializer from every constructor, an init capture's initializer in a default) is a class of its
// own each time it is met: with two such lambdas per level calling the level below, 24 deep, every path used to be
// walked (2^24). Each cast is reported once.
namespace NDefaultArguments
{
	inline int fg_Level0() { return ++*const_cast<int *>(fg_P()); }
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: const is taken away here from what 'fg_P' returns, which isn't declared to be a part of wh{{.*}}
	inline int fg_Level1(int _Value = [] { return fg_Level0(); }() + [] { return fg_Level0(); }()) { return _Value; }
	inline int fg_Level2(int _Value = [] { return fg_Level1(); }() + [] { return fg_Level1(); }()) { return _Value; }
	inline int fg_Level3(int _Value = [] { return fg_Level2(); }() + [] { return fg_Level2(); }()) { return _Value; }
	inline int fg_Level4(int _Value = [] { return fg_Level3(); }() + [] { return fg_Level3(); }()) { return _Value; }
	inline int fg_Level5(int _Value = [] { return fg_Level4(); }() + [] { return fg_Level4(); }()) { return _Value; }
	inline int fg_Level6(int _Value = [] { return fg_Level5(); }() + [] { return fg_Level5(); }()) { return _Value; }
	inline int fg_Level7(int _Value = [] { return fg_Level6(); }() + [] { return fg_Level6(); }()) { return _Value; }
	inline int fg_Level8(int _Value = [] { return fg_Level7(); }() + [] { return fg_Level7(); }()) { return _Value; }
	inline int fg_Level9(int _Value = [] { return fg_Level8(); }() + [] { return fg_Level8(); }()) { return _Value; }
	inline int fg_Level10(int _Value = [] { return fg_Level9(); }() + [] { return fg_Level9(); }()) { return _Value; }
	inline int fg_Level11(int _Value = [] { return fg_Level10(); }() + [] { return fg_Level10(); }()) { return _Value; }
	inline int fg_Level12(int _Value = [] { return fg_Level11(); }() + [] { return fg_Level11(); }()) { return _Value; }
	inline int fg_Level13(int _Value = [] { return fg_Level12(); }() + [] { return fg_Level12(); }()) { return _Value; }
	inline int fg_Level14(int _Value = [] { return fg_Level13(); }() + [] { return fg_Level13(); }()) { return _Value; }
	inline int fg_Level15(int _Value = [] { return fg_Level14(); }() + [] { return fg_Level14(); }()) { return _Value; }
	inline int fg_Level16(int _Value = [] { return fg_Level15(); }() + [] { return fg_Level15(); }()) { return _Value; }
	inline int fg_Level17(int _Value = [] { return fg_Level16(); }() + [] { return fg_Level16(); }()) { return _Value; }
	inline int fg_Level18(int _Value = [] { return fg_Level17(); }() + [] { return fg_Level17(); }()) { return _Value; }
	inline int fg_Level19(int _Value = [] { return fg_Level18(); }() + [] { return fg_Level18(); }()) { return _Value; }
	inline int fg_Level20(int _Value = [] { return fg_Level19(); }() + [] { return fg_Level19(); }()) { return _Value; }
	inline int fg_Level21(int _Value = [] { return fg_Level20(); }() + [] { return fg_Level20(); }()) { return _Value; }
	inline int fg_Level22(int _Value = [] { return fg_Level21(); }() + [] { return fg_Level21(); }()) { return _Value; }
	inline int fg_Level23(int _Value = [] { return fg_Level22(); }() + [] { return fg_Level22(); }()) { return _Value; }
	inline int fg_Level24(int _Value = [] { return fg_Level23(); }() + [] { return fg_Level23(); }()) { return _Value; }
	int fg_Use() { return fg_Level24(); }
}
namespace NDefaultMemberInitializers
{
	struct CLevel0 { int m_V = ++*const_cast<int *>(fg_P()); };
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: const is taken away here from what 'fg_P' returns, which isn't declared to be a part of wh{{.*}}
	struct CLevel1 { int m_V = [] { return CLevel0{}.m_V; }() + [] { return CLevel0{}.m_V; }(); };
	struct CLevel2 { int m_V = [] { return CLevel1{}.m_V; }() + [] { return CLevel1{}.m_V; }(); };
	struct CLevel3 { int m_V = [] { return CLevel2{}.m_V; }() + [] { return CLevel2{}.m_V; }(); };
	struct CLevel4 { int m_V = [] { return CLevel3{}.m_V; }() + [] { return CLevel3{}.m_V; }(); };
	struct CLevel5 { int m_V = [] { return CLevel4{}.m_V; }() + [] { return CLevel4{}.m_V; }(); };
	struct CLevel6 { int m_V = [] { return CLevel5{}.m_V; }() + [] { return CLevel5{}.m_V; }(); };
	struct CLevel7 { int m_V = [] { return CLevel6{}.m_V; }() + [] { return CLevel6{}.m_V; }(); };
	struct CLevel8 { int m_V = [] { return CLevel7{}.m_V; }() + [] { return CLevel7{}.m_V; }(); };
	struct CLevel9 { int m_V = [] { return CLevel8{}.m_V; }() + [] { return CLevel8{}.m_V; }(); };
	struct CLevel10 { int m_V = [] { return CLevel9{}.m_V; }() + [] { return CLevel9{}.m_V; }(); };
	struct CLevel11 { int m_V = [] { return CLevel10{}.m_V; }() + [] { return CLevel10{}.m_V; }(); };
	struct CLevel12 { int m_V = [] { return CLevel11{}.m_V; }() + [] { return CLevel11{}.m_V; }(); };
	struct CLevel13 { int m_V = [] { return CLevel12{}.m_V; }() + [] { return CLevel12{}.m_V; }(); };
	struct CLevel14 { int m_V = [] { return CLevel13{}.m_V; }() + [] { return CLevel13{}.m_V; }(); };
	struct CLevel15 { int m_V = [] { return CLevel14{}.m_V; }() + [] { return CLevel14{}.m_V; }(); };
	struct CLevel16 { int m_V = [] { return CLevel15{}.m_V; }() + [] { return CLevel15{}.m_V; }(); };
	struct CLevel17 { int m_V = [] { return CLevel16{}.m_V; }() + [] { return CLevel16{}.m_V; }(); };
	struct CLevel18 { int m_V = [] { return CLevel17{}.m_V; }() + [] { return CLevel17{}.m_V; }(); };
	struct CLevel19 { int m_V = [] { return CLevel18{}.m_V; }() + [] { return CLevel18{}.m_V; }(); };
	struct CLevel20 { int m_V = [] { return CLevel19{}.m_V; }() + [] { return CLevel19{}.m_V; }(); };
	struct CLevel21 { int m_V = [] { return CLevel20{}.m_V; }() + [] { return CLevel20{}.m_V; }(); };
	struct CLevel22 { int m_V = [] { return CLevel21{}.m_V; }() + [] { return CLevel21{}.m_V; }(); };
	struct CLevel23 { int m_V = [] { return CLevel22{}.m_V; }() + [] { return CLevel22{}.m_V; }(); };
	struct CLevel24 { int m_V = [] { return CLevel23{}.m_V; }() + [] { return CLevel23{}.m_V; }(); };
	int fg_Use() { return CLevel24{}.m_V; }
}
namespace NInitCaptures
{
	inline int fg_Level0() { return ++*const_cast<int *>(fg_P()); }
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: const is taken away here from what 'fg_P' returns, which isn't declared to be a part of wh{{.*}}
	inline int fg_Level1(int _Value = [a = [] { return fg_Level0(); }(), b = [] { return fg_Level0(); }()] { return a + b; }()) { return _Value; }
	inline int fg_Level2(int _Value = [a = [] { return fg_Level1(); }(), b = [] { return fg_Level1(); }()] { return a + b; }()) { return _Value; }
	inline int fg_Level3(int _Value = [a = [] { return fg_Level2(); }(), b = [] { return fg_Level2(); }()] { return a + b; }()) { return _Value; }
	inline int fg_Level4(int _Value = [a = [] { return fg_Level3(); }(), b = [] { return fg_Level3(); }()] { return a + b; }()) { return _Value; }
	inline int fg_Level5(int _Value = [a = [] { return fg_Level4(); }(), b = [] { return fg_Level4(); }()] { return a + b; }()) { return _Value; }
	inline int fg_Level6(int _Value = [a = [] { return fg_Level5(); }(), b = [] { return fg_Level5(); }()] { return a + b; }()) { return _Value; }
	inline int fg_Level7(int _Value = [a = [] { return fg_Level6(); }(), b = [] { return fg_Level6(); }()] { return a + b; }()) { return _Value; }
	inline int fg_Level8(int _Value = [a = [] { return fg_Level7(); }(), b = [] { return fg_Level7(); }()] { return a + b; }()) { return _Value; }
	inline int fg_Level9(int _Value = [a = [] { return fg_Level8(); }(), b = [] { return fg_Level8(); }()] { return a + b; }()) { return _Value; }
	inline int fg_Level10(int _Value = [a = [] { return fg_Level9(); }(), b = [] { return fg_Level9(); }()] { return a + b; }()) { return _Value; }
	inline int fg_Level11(int _Value = [a = [] { return fg_Level10(); }(), b = [] { return fg_Level10(); }()] { return a + b; }()) { return _Value; }
	inline int fg_Level12(int _Value = [a = [] { return fg_Level11(); }(), b = [] { return fg_Level11(); }()] { return a + b; }()) { return _Value; }
	inline int fg_Level13(int _Value = [a = [] { return fg_Level12(); }(), b = [] { return fg_Level12(); }()] { return a + b; }()) { return _Value; }
	inline int fg_Level14(int _Value = [a = [] { return fg_Level13(); }(), b = [] { return fg_Level13(); }()] { return a + b; }()) { return _Value; }
	inline int fg_Level15(int _Value = [a = [] { return fg_Level14(); }(), b = [] { return fg_Level14(); }()] { return a + b; }()) { return _Value; }
	inline int fg_Level16(int _Value = [a = [] { return fg_Level15(); }(), b = [] { return fg_Level15(); }()] { return a + b; }()) { return _Value; }
	inline int fg_Level17(int _Value = [a = [] { return fg_Level16(); }(), b = [] { return fg_Level16(); }()] { return a + b; }()) { return _Value; }
	inline int fg_Level18(int _Value = [a = [] { return fg_Level17(); }(), b = [] { return fg_Level17(); }()] { return a + b; }()) { return _Value; }
	inline int fg_Level19(int _Value = [a = [] { return fg_Level18(); }(), b = [] { return fg_Level18(); }()] { return a + b; }()) { return _Value; }
	inline int fg_Level20(int _Value = [a = [] { return fg_Level19(); }(), b = [] { return fg_Level19(); }()] { return a + b; }()) { return _Value; }
	inline int fg_Level21(int _Value = [a = [] { return fg_Level20(); }(), b = [] { return fg_Level20(); }()] { return a + b; }()) { return _Value; }
	inline int fg_Level22(int _Value = [a = [] { return fg_Level21(); }(), b = [] { return fg_Level21(); }()] { return a + b; }()) { return _Value; }
	inline int fg_Level23(int _Value = [a = [] { return fg_Level22(); }(), b = [] { return fg_Level22(); }()] { return a + b; }()) { return _Value; }
	inline int fg_Level24(int _Value = [a = [] { return fg_Level23(); }(), b = [] { return fg_Level23(); }()] { return a + b; }()) { return _Value; }
	int fg_Use() { return fg_Level24(); }
}
