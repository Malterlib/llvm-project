// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -fblocks -I %S/Inputs

// The set and map operators of the framework (R362): written with an explicit object, which keeps its entries as an lvalue and gives them away as an rvalue: DMibKeepsEntriesIf of that. Their own bodies are held to it for the instantiation at hand, by `_This`, a forward and a cast of it. W: reported; C: clean.
#include "malterlib-runs-in-place.h"
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency; using namespace NMib::NContainer;
#define KEEPS DMibKeepsEntries
template <typename T> inline constexpr bool gc_bRValue = false; template <typename T> inline constexpr bool gc_bRValue<T &&> = true;
#define KEEPSL DMibKeepsEntriesIf(!gc_bRValue<tf_CThis &&>)
template <typename T> struct DMibEntryContainer(T) TCSetX { T *mp_p = nullptr; TCSetX(); TCSetX(TCSetX const &); TCSetX(TCSetX &&); ~TCSetX(); bool f_IsEmpty() const; DMibRemovesEntries void f_Clear(); DMibRemovesEntries bool f_Remove(T const &); DMibAddsEntry void f_Insert(T const &); DMibGivesEntry T *begin(); DMibGivesEntry T *end(); void f_Und();
	template <typename tf_CThis> KEEPSL TCSetX f_Or(this tf_CThis &&_This, TCSetX const &_Right) { if constexpr (gc_bRValue<tf_CThis &&>) { TCSetX Return(fg_Move(_This)); return Return; } else { TCSetX Return(static_cast<TCSetX const &>(_This)); return Return; } } // C
	template <typename tf_CThis> KEEPSL TCSetX f_And(this tf_CThis &&_This, TCSetX const &_Right) { if constexpr (gc_bRValue<tf_CThis &&>) _This.f_Clear(); return {}; } // C
	template <typename tf_CThis> KEEPSL TCSetX operator | (this tf_CThis &&_This, TCSetX const &_Right) { return fg_Forward<tf_CThis>(_This).f_Or(_Right); } // C
	template <typename tf_CThis> KEEPSL TCSetX operator & (this tf_CThis &&_This, TCSetX const &_Right) { return static_cast<tf_CThis &&>(_This).f_And(_Right); } // C
	template <typename tf_CThis> KEEPS TCSetX f_Bad(this tf_CThis &&_This) { return fg_Forward<tf_CThis>(_This).f_And(TCSetX()); } // W the plain word is wrong for an rvalue
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'f_Bad' is declared DMibKeepsEntries, but the options' lists say it removes entries; a declaration and the lists must agree (a configuration{{.*}}
	template <typename tf_CThis> KEEPSL TCSetX f_Bad2(this tf_CThis &&_This) { _This.f_Clear(); return {}; } // W for an lvalue
// CHECK-MESSAGES: :[[@LINE-1]]:77: warning: 'f_Bad2' is declared DMibKeepsEntriesIf, but its object loses entries by 'f_Clear' here, which is declared DMibRemovesEntries; one of the tw{{.*}}
	template <typename tf_CThis> KEEPSL TCSetX f_Bad3(this tf_CThis &&_This) { fg_Forward<tf_CThis>(_This).f_Und(); return {}; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:77: warning: 'f_Bad3' is declared DMibKeepsEntriesIf, which its callers take to keep the entries of its object, but 'f_Und', which it calls on it here, i{{.*}}
	template <typename tf_CThis> KEEPS TCSetX f_Bad4(this tf_CThis &_This) { fg_Move(_This).f_Or(_This); return {}; } // W gives it away
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'f_Bad4' is declared DMibKeepsEntries, but the options' lists say it removes entries; a declaration and the lists must agree (a configuratio{{.*}}
	template <typename tf_CThis> KEEPSL TCSetX f_Bad5(this tf_CThis &&_This, T const &_t) { auto &This = _This; [&] { This.f_Insert(_t); }(); return {}; } // W by a name, in a closure
// CHECK-MESSAGES: :[[@LINE-1]]:116: warning: 'f_Bad5' is declared DMibKeepsEntriesIf, but its object can get one more entry by 'f_Insert' here; declare it DMibAddsEntry (names rule N1a){{.*}}
};
using CS = TCSetX<int>;
void fg_Inst(CS &_a, CS const &_c) { _a.f_Bad(); CS().f_Bad(); _a.f_Bad2(); CS().f_Bad2(); _a.f_Bad3(); _a.f_Bad4(); _a.f_Bad5(1); (void)(_c | _c); (void)(_a | _c); (void)(CS() | _c); (void)(_a & _c); (void)(CS() & _c); }
struct CSetActor : CPhaseActor
{
	void f_F01(CS const &_O) { auto R = mp_Set | _O; } // C an lvalue
	void f_F02(CS const &_O) { auto R = fg_Move(mp_Set) | _O; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'mp_Set' is declared to lose entries only in Destroy, but it loses or moves entries by 'operator|' here without the authority of those phase{{.*}}
	void f_F03(CS const &_O) { auto R = mp_Set & _O; } // C
	void f_F04(CS const &_O) { auto R = fg_Move(mp_Set) & _O; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'mp_Set' is declared to lose entries only in Destroy, but it loses or moves entries by 'operator&' here without the authority of those phase{{.*}}
	void f_F05(CS const &_O) { auto R = mp_Set.f_And(_O); } // C
	void f_F07(CS const &_O) { auto R = fg_Move(mp_Set).f_Or(_O); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'mp_Set' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Or' here without the authority of those phases on {{.*}}
	DMibActorPhase(Destroy) void fp_F08(CS const &_O) { auto R = fg_Move(mp_Set) | _O; } // C in the phase
	DMibActorEntries(Destroy) CS mp_Set;
};
void fg_K1(KEEPS CS &_s, CS const &_O) { auto R = _s | _O; auto Q = _s.f_And(_O); } // C
void fg_K2(KEEPS CS &_s, CS const &_O) { auto R = fg_Move(_s) | _O; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: '_s' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'operator|' here (names rule N1a) [{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:59: warning: '_s' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
// The map's, whose `return _This;` of an lvalue copies it by a constructor that takes it unconst: that parameter needs the word.
template <typename T> struct DMibEntryContainer(T) TCMapX { T *mp_p = nullptr; TCMapX(); TCMapX(DMibKeepsEntries TCMapX &); TCMapX(TCMapX const &); TCMapX(TCMapX &&); ~TCMapX(); bool f_IsEmpty() const; DMibRemovesEntries void f_Clear();
	template <typename tf_CThis> KEEPSL TCMapX f_Xor(this tf_CThis &&_This, TCMapX const &_Right) { if constexpr (gc_bRValue<tf_CThis &&>) return TCMapX(fg_Move(_This)); else return _This; } // C
	template <typename tf_CThis> KEEPSL TCMapX f_Difference(this tf_CThis &&_This, TCMapX const &_Right) { if constexpr (gc_bRValue<tf_CThis &&>) _This.f_Clear(); return {}; } // C
	template <typename tf_CThis> KEEPSL TCMapX operator ^ (this tf_CThis &&_This, TCMapX const &_Right) { return fg_Forward<tf_CThis>(_This).f_Xor(_Right); } // C
	template <typename tf_CThis> KEEPSL TCMapX operator ^ (this tf_CThis &&_This, TCMapX &&_Right) { return fg_Forward<tf_CThis>(_This).f_Xor(_Right); } // C
	template <typename tf_CThis> KEEPSL TCMapX operator - (this tf_CThis &&_This, TCMapX const &_Right) { return fg_Forward<tf_CThis>(_This).f_Difference(_Right); } // C
};
template <typename T> struct DMibEntryContainer(T) TCMapY { T *mp_p = nullptr; TCMapY(); TCMapY(TCMapY &); TCMapY(TCMapY const &); TCMapY(TCMapY &&); ~TCMapY(); template <typename tf_CThis> KEEPSL TCMapY f_Xor(this tf_CThis &&_This) { if constexpr (gc_bRValue<tf_CThis &&>) return TCMapY(fg_Move(_This)); else return _This; } // C what the constructor it is given to does is out of sight here (a row): nothing says it at the parameter
};
using CMx = TCMapX<int>; void fg_InstY(TCMapY<int> &_y) { (void)_y.f_Xor(); }
struct CMapActor : CPhaseActor
{
	void f_E01(CMx const &_O) { auto R = mp_Map ^ _O; } // C
	void f_E02(CMx const &_O) { auto R = fg_Move(mp_Map) ^ _O; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'mp_Map' is declared to lose entries only in Destroy, but it loses or moves entries by 'operator^' here without the authority of those phase{{.*}}
	void f_E03(CMx const &_O) { auto R = mp_Map - _O; } // C
	void f_E04(CMx const &_O) { auto R = fg_Move(mp_Map) - _O; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'mp_Map' is declared to lose entries only in Destroy, but it loses or moves entries by 'operator-' here without the authority of those phase{{.*}}
	void f_E05(CMx const &_O) { auto R = mp_Map.f_Xor(_O); } // C
	void f_E06(CMx const &_O) { auto R = mp_Map.f_Difference(_O); } // C
	void f_E09(CMx _O) { auto R = _O ^ fg_Move(mp_Map); } // W the right operand
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'mp_Map' is declared to lose entries only in Destroy, but it is moved from here without the authority of those phases on its own object (nam{{.*}}
	DMibActorEntries(Destroy) CMx mp_Map;
};
// A condition that is false, or that is none: the function is as one that declares nothing, which its calls report.
struct CCond : CS { DMibKeepsEntriesIf(true) void f_T() { f_K(); } KEEPS void f_K(); DMibKeepsEntriesIf(false) void f_F() { f_Clear(); } DMibKeepsEntriesIf(sizeof(int) == 4) void f_S() { f_Clear(); } // W the last
// CHECK-MESSAGES: :[[@LINE-1]]:188: warning: 'f_S' is declared DMibKeepsEntriesIf, but its object loses entries by 'f_Clear' here, which is declared DMibRemovesEntries; one of the two d{{.*}}
};
void fg_K3(KEEPS CCond &_s) { _s.f_T(); _s.f_S(); } // C
void fg_K4(KEEPS CCond &_s) { _s.f_F(); } // W its condition is false
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: '_s' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_F' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
