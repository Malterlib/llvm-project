// The precompiled header of plugin-pch-places.cpp: one wrong body, or one class with the flag of a phase, in each place
// that the compile of the header or that of a unit makes.
#pragma once
#include "malterlib-actor-phase.h"

DMibStaticStorage extern char const *g_pStatic;

// Wrong: a pointer declared to have static storage is given the address of a local.
#define DWrong char Local = 0; g_pStatic = &Local
// A class derived from CBase##d_Name that holds the flag of a phase, which a unit ends through a pointer to CBase##d_Name.
#define DHolder(d_Name) struct CHolder##d_Name : CBase##d_Name { DMibActorPhaseFlag(Destroy) bool m_bDestroyed = false; }
#define DBase(d_Name) struct CBase##d_Name { virtual ~CBase##d_Name(); }

namespace NPlaces
{
	// Bodies that the header has.
	inline void fg_Inline() { DWrong; }
	static void fg_Static() { DWrong; }
	constexpr int fg_Constexpr(int _Value) { if (_Value) { DWrong; } return 0; }
	struct CMember { void f_Run() { DWrong; } };
	struct CFriend { friend void fg_Friend(CFriend const &) { DWrong; } };
	struct CInitializer { int m_Value = [] { DWrong; return 0; }(); };
	struct CAggregate { int m_First; int m_Second = [] { DWrong; return 0; }(); };
	struct CHeld { TCFunction<void ()> m_fHeld = [] { DWrong; }; };
	inline int fg_Argument(int _Value = [] { DWrong; return 0; }()) { return _Value; }
	inline auto g_fVariable = [] { DWrong; };
	inline auto g_fNeverCalled = [] { DWrong; };
	inline auto fg_Returns() { return [] { DWrong; }; }
	inline auto g_fNested = [] { struct CIn { static void fs_Run() { DWrong; } }; CIn::fs_Run(); };
	struct CStatic { static inline auto const mcs_fRun = [] { DWrong; }; };
	using FDecltype = decltype([] { DWrong; });
	inline TCFuture<int> fg_Coroutine() { DWrong; co_return 0; }

	// Bodies that a unit makes of the header's templates.
	template <typename t_CValue> struct TCMember { t_CValue m_Value; void f_Run() { DWrong; } };
	template <typename t_CValue> struct TCCompleted { t_CValue m_Value; void f_Run() { DWrong; } };
	inline int fg_Completes() { return sizeof(TCCompleted<int>); }
	template <typename t_CValue> struct TCBoth { void f_Run() { DWrong; } };
	inline void fg_UsesBoth() { TCBoth<int>().f_Run(); }
	template <typename t_CValue> void fg_Function(t_CValue) { DWrong; }
	template <typename t_CValue> void fg_Pending(t_CValue) { DWrong; }
	inline void fg_LeavesPending() { fg_Pending(1); }
	template <typename t_CValue> auto fg_Deduced(t_CValue) { DWrong; return 0; }
	template <typename t_CValue> TCFuture<int> fg_CoroutineOf(t_CValue) { DWrong; co_return 0; }
	template <typename t_CValue> struct TCFriend { friend void fg_FriendOf(TCFriend const &) { DWrong; } };
	template <typename t_CValue> struct TCOuter { struct CInner { void f_Run() { DWrong; } }; };
	struct CMemberTemplate { template <typename t_CValue> void f_Run(t_CValue) { DWrong; } };
	template <typename t_CValue> int fg_ArgumentOf(t_CValue, int _Value = [] { DWrong; return 0; }()) { return _Value; }
	template <typename t_CValue> void fg_LocalClass(t_CValue) { struct CIn { void f_Run() { DWrong; } }; CIn().f_Run(); }
	template <typename t_CValue> inline auto g_fVariableOf = [] { DWrong; };
	template <typename t_CValue> struct TCInitializer { t_CValue m_Value = [] { DWrong; return 0; }(); };
	template <typename t_CValue> struct TCInitializerOfCompleted { t_CValue m_Value = [] { DWrong; return 0; }(); };
	inline int fg_CompletesInitializer() { return sizeof(TCInitializerOfCompleted<int>); }
	template <typename t_CValue> struct TCHeld { t_CValue m_Value; TCFunction<void ()> m_fHeld = [] { DWrong; }; };
	template <typename t_CValue> struct TCStatic { static inline int ms_Value = [] { DWrong; return 0; }(); };
	template <typename t_CValue> struct TCVirtual { virtual ~TCVirtual() = default; virtual void f_Run() { DWrong; } };
	template <typename t_CValue> struct TCDestroyed { ~TCDestroyed() { DWrong; } };
	struct CDestroys { TCDestroyed<int> m_Member; };
	template <typename t_CValue> struct TCExplicit { void f_Run() { DWrong; } };
	template <typename t_CValue, typename t_FRun = decltype([] { DWrong; })> void fg_ClosureArgument(t_CValue) { t_FRun()(); }
	template <typename t_CValue> using TFAlias = decltype([](t_CValue *_pValue = nullptr) { DWrong; });
	inline auto g_fGeneric = [](auto) { DWrong; };
	inline auto g_fGenericNested = [](auto) { auto fIn = [] { DWrong; }; fIn(); };
	// Of a generic closure, also the checks that look at what is written.
	TCFuture<int> fg_Suspend();
	inline auto g_fGenericCapture = [](auto) { int Value = 0; (void)[&Value]() -> TCFuture<int> { co_await fg_Suspend(); co_return Value; }(); };

	// (Right: a closure that the header and a unit both make.)
	template <typename t_CValue> concept cRequires = requires (t_CValue _Value) { [] { struct CIn { void f_Run() { } }; CIn().f_Run(); }; };
	inline constexpr bool gc_bRequires = cRequires<int>;

	// Bodies that a unit writes of what the header declares.
	template <typename t_CValue> void fg_Specialized(t_CValue);
	template <typename t_CValue> struct TCSpecialized;
	template <typename t_CValue> struct TCOutOfLine { void f_Run(); };
	struct COutOfLine { void f_Run(); struct CInner; };
	template <typename t_CValue> struct TCOutOfLineInner { struct CInner; template <typename t_CInner> struct TCInner; };
	template <typename t_CValue> struct TCOutOfLinePartial { template <typename t_CInner> struct TCInner; template <typename t_CInner> struct TCInner<t_CInner *> { void f_Run(); }; };

	// Declarations that are judged as a unit instantiates them: no default member initializer, a word that names nothing, an override
	// that loses the word of what it overrides.
	template <typename t_CValue> struct TCUninitialized { DMibStaticStorage t_CValue const *m_pStatic; };
	template <typename t_CValue> struct TCUninitialized<t_CValue *> { DMibStaticStorage t_CValue const *m_pStatic; };
	template <typename t_CValue> struct TCUninitializedPlain { DMibStaticStorage char const *m_pStatic; };
	template <typename t_CValue> struct TCUninitializedInner { struct CInner { DMibStaticStorage t_CValue const *m_pStatic; }; };
	template <typename t_CValue> struct TCWord { t_CValue m_Value; DMibReturnsPart(m_Nothing) t_CValue *f_Get(); };
	template <typename t_CValue> struct TCWordTemplate
	{
		t_CValue m_Value;
		template <typename tf_CValue> DMibReturnsPart(m_Nothing) t_CValue *f_Used(tf_CValue) { return &m_Value; }
		template <typename tf_CValue> DMibReturnsPart(m_Nothing) t_CValue *f_Unused(tf_CValue) { return &m_Value; }
	};
	template <typename t_CValue> struct DMibKeepsContentWithin TCWithin { t_CValue m_Value; t_CValue *f_Give() { return &m_Value; } };
	template <typename t_CValue> struct DMibKeepsContentWithin TCWithinExplicit { t_CValue m_Value; t_CValue *f_Give() { return &m_Value; } };
	extern template struct TCWithinExplicit<int>;
	template <typename t_CValue> struct DMibKeepsContentWithin TCWithinExtern { t_CValue m_Value; t_CValue *f_Give() { return &m_Value; } };
	struct DMibKeepsContentWithin CWithin { int m_Value = 0; int *f_InHeader() { return &m_Value; } int *f_InUnit(); };
	struct CWordBase { int m_Value = 0; virtual ~CWordBase(); DMibReturnsPart() virtual int *f_Get(); };
	template <typename t_CValue> struct TCOverride : CWordBase { t_CValue m_Own; int *f_Get() override; };

	// Classes derived from a base, wherever they are written.
	DBase(Named); DHolder(Named);
	DBase(Function); inline void fg_HolderFunction() { DHolder(Function) Holder; }
	DBase(Friend); struct CFriendHolder { friend void fg_HolderFriend(CFriendHolder const &) { DHolder(Friend) Holder; } };
	DBase(FriendOf); template <typename t_CValue> struct TCFriendHolder { friend void fg_HolderFriendOf(TCFriendHolder const &) { DHolder(FriendOf) Holder; } };
	inline void fg_UsesFriendOf() { fg_HolderFriendOf(TCFriendHolder<int>()); }
	DBase(Closure); inline auto g_fHolderClosure = [] { DHolder(Closure) Holder; };
	DBase(Block); inline void fg_HolderBlock() { (void)^{ DHolder(Block) Holder; }; }
	DBase(BlockVariable); inline void (^g_fHolderBlock)() = ^{ DHolder(BlockVariable) Holder; };
	DBase(Method);
	DBase(Plain); struct CPlain : CBasePlain { int m_Value = 0; };
	DBase(Unit);
}

__attribute__((objc_root_class)) @interface CPlacesObject
- (void)f_Make;
- (void)f_Run;
@end
@implementation CPlacesObject
- (void)f_Make { using namespace NPlaces; DHolder(Method) Holder; }
- (void)f_Run { DWrong; }
@end
