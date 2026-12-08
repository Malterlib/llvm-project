// RUN: clang-tidy --checks='-*,malterlib-actor-phase' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: dump}}" %s -- -std=c++23 -I %S/Inputs 2>/dev/null | FileCheck %s --enable-var-scope

// Assignment 59 slice a: the lowering records, of each call and construct,
// what it does to each operand that is a listed container (listEffectOf, the
// list(OPERAND: EFFECT) of the dump) and which operands it binds to an rvalue
// reference or consumes by the callee's declaration (rvalue(OPERAND)). Only
// with the phase rows' debug option; no rule reads them yet.
#include "malterlib-actor-phase.h"
namespace NL
{
	template <typename t_CType>
	t_CType &&fg_Move(t_CType &_Value);
	template <typename t_CType>
	void fg_TakeRef(t_CType &_Value);
	template <typename t_CType>
	void fg_TakeConst(t_CType const &_Value);
	struct CE { int m_V = 0; };
	template <typename t_CKey, typename t_CValue>
	struct TCMap
	{
		struct CIterator
		{
			void f_Remove();
		};
		TCMap();
		TCMap(TCMap &&_Other);
		TCMap(TCMap const &_Other);
		~TCMap();
		TCMap &operator = (TCMap &&_Other);
		t_CValue &operator [] (t_CKey const &_Key);
		t_CValue *f_FindEqual(t_CKey const &_Key);
		bool f_Remove(t_CKey const &_Key);
		void f_Clear();
		int f_GetLen() const;
		CIterator f_GetIterator();
		template <typename tf_CThis>
		TCMap f_Xor(this tf_CThis &&_This, TCMap const &_Right);
		TCMap &operator -= (TCMap const &_Other);
		TCMap &operator += (TCMap const &_Other);
		template <typename tf_FVisit>
		void f_ForEach(tf_FVisit &&_fVisit) {}
	};
}
using CMap = NL::TCMap<int, NL::CE>;
struct CActorA : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M;
	void f_Calls();
};

void CActorA::f_Calls()
{
	mp_M.f_Remove(1);
	mp_M.f_Clear();
	(void)mp_M.f_GetLen();
	(void)mp_M.f_FindEqual(1);
	(void)mp_M[1];
	mp_M = {};
	mp_M -= CMap();
	mp_M += CMap();
	(void)mp_M.f_GetIterator();
	mp_M.f_ForEach([](auto &) {});
	(void)mp_M.f_Xor(CMap());
	(void)NL::fg_Move(mp_M).f_Xor(CMap());
	auto Copy = mp_M;
	auto Taken = NL::fg_Move(mp_M);
	NL::fg_TakeRef(mp_M);
	NL::fg_TakeConst(mp_M);
	mp_M.~TCMap();
}
// CHECK-LABEL: root CActorA::f_Calls function
// CHECK: call direct NL::TCMap<int, NL::CE>::f_Remove [This.Field(mp_M), {{.*}}] list(0: removes key) throws
// CHECK: call direct NL::TCMap<int, NL::CE>::f_Clear [This.Field(mp_M)] list(0: removes) throws
// CHECK: call direct NL::TCMap<int, NL::CE>::f_GetLen [This.Field(mp_M)] list(0: const)
// CHECK: call direct NL::TCMap<int, NL::CE>::f_FindEqual [This.Field(mp_M), {{.*}}] list(0: harmless) throws
// CHECK: call direct NL::TCMap<int, NL::CE>::operator[] [This.Field(mp_M), {{.*}}] list(0: lookup) throws
// CHECK: call direct NL::TCMap<int, NL::CE>::operator= [This.Field(mp_M), {{.*}}] list(0: removes) list(1: not-listed) rvalue(1) throws
// CHECK: call direct NL::TCMap<int, NL::CE>::operator-= [This.Field(mp_M), {{.*}}] list(0: removes) list(1: not-listed) throws
// CHECK: call direct NL::TCMap<int, NL::CE>::operator+= [This.Field(mp_M), {{.*}}] list(0: adds) list(1: not-listed) throws
// CHECK: call direct NL::TCMap<int, NL::CE>::f_GetIterator [This.Field(mp_M)] -> {{.*}} list(0: makes-iterator) throws
// CHECK: call direct NL::TCMap<int, NL::CE>::f_ForEach [This.Field(mp_M), {{.*}}] list(0: given-callable) rvalue(1) throws
// CHECK: call direct NL::TCMap<int, NL::CE>::f_Xor [This.Field(mp_M), {{.*}}] -> {{.*}} list(0: harmless) list(1: not-listed) throws
// CHECK: [[MOVED:%[0-9]+]] = call direct NL::fg_Move [&This.Field(mp_M)] list(0: not-listed) throws
// CHECK: call direct NL::TCMap<int, NL::CE>::f_Xor [[[MOVED]], {{.*}}] -> {{.*}} list(0: consumes) list(1: not-listed) rvalue(0) throws
// CHECK: construct Local(Copy) NL::TCMap<int, NL::CE>::TCMap [&This.Field(mp_M)] list(0: copies) throws
// CHECK: construct Local(Taken) NL::TCMap<int, NL::CE>::TCMap [%{{[0-9]+}}] list(0: not-listed) rvalue(0) throws
// CHECK: call direct NL::fg_TakeRef [&This.Field(mp_M)] list(0: not-listed) throws
// CHECK: call direct NL::fg_TakeConst [&This.Field(mp_M)] list(0: not-listed) throws
// CHECK: call direct NL::TCMap<int, NL::CE>::~TCMap [This.Field(mp_M)] list(0: removes)
