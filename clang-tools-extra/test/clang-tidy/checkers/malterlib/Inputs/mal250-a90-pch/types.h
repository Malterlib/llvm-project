// The precompiled header of mal250-a90-pch-loaded-types.cpp: classes derived from one base with a virtual destructor,
// each holding a phase flag and members of class templates made with it, and the listed TCMap made with them. Through
// a precompiled header, a derived class the unit names is loaded without its members: the flag query of a delete
// through the base loads them and the types they are declared with, and the expansion of the related classes loads
// what the listed containers' member functions give.
#pragma once
#include "malterlib-actor-phase.h"

namespace NA90
{
	template <int t_N, typename t_CValue>
	struct TCLayer
	{
		t_CValue m_Value;
		TCMap<int, t_CValue> m_Map;
		t_CValue m_Array[2];
		TCMap<t_CValue *, TCLayer *>::CIterator m_Iterator;
	};
	struct CBase
	{
		virtual ~CBase();
	};
	struct CDerived0 : CBase
	{
		DMibActorPhaseFlag(Destroy) bool m_bDestroyed = false;
		TCLayer<0, int> m_A;
		TCLayer<0, float> m_B;
		TCLayer<0, CBase *> m_C;
		TCLayer<0, TCLayer<0, char>> m_D;
		TCMap<int, TCLayer<0, short>> m_E;
	};
	struct CDerived1 : CBase
	{
		DMibActorPhaseFlag(Destroy) bool m_bDestroyed = false;
		TCLayer<1, int> m_A;
		TCLayer<1, float> m_B;
		TCLayer<1, CBase *> m_C;
		TCLayer<1, TCLayer<1, char>> m_D;
		TCMap<int, TCLayer<1, short>> m_E;
	};
	struct CDerived2 : CBase
	{
		DMibActorPhaseFlag(Destroy) bool m_bDestroyed = false;
		TCLayer<2, int> m_A;
		TCLayer<2, float> m_B;
		TCLayer<2, CBase *> m_C;
		TCLayer<2, TCLayer<2, char>> m_D;
		TCMap<int, TCLayer<2, short>> m_E;
	};
	struct CDerived3 : CBase
	{
		DMibActorPhaseFlag(Destroy) bool m_bDestroyed = false;
		TCLayer<3, int> m_A;
		TCLayer<3, float> m_B;
		TCLayer<3, CBase *> m_C;
		TCLayer<3, TCLayer<3, char>> m_D;
		TCMap<int, TCLayer<3, short>> m_E;
	};
	struct CDerived4 : CBase
	{
		DMibActorPhaseFlag(Destroy) bool m_bDestroyed = false;
		TCLayer<4, int> m_A;
		TCLayer<4, float> m_B;
		TCLayer<4, CBase *> m_C;
		TCLayer<4, TCLayer<4, char>> m_D;
		TCMap<int, TCLayer<4, short>> m_E;
	};
	struct CDerived5 : CBase
	{
		DMibActorPhaseFlag(Destroy) bool m_bDestroyed = false;
		TCLayer<5, int> m_A;
		TCLayer<5, float> m_B;
		TCLayer<5, CBase *> m_C;
		TCLayer<5, TCLayer<5, char>> m_D;
		TCMap<int, TCLayer<5, short>> m_E;
	};
	struct CDerived6 : CBase
	{
		DMibActorPhaseFlag(Destroy) bool m_bDestroyed = false;
		TCLayer<6, int> m_A;
		TCLayer<6, float> m_B;
		TCLayer<6, CBase *> m_C;
		TCLayer<6, TCLayer<6, char>> m_D;
		TCMap<int, TCLayer<6, short>> m_E;
	};
	struct CDerived7 : CBase
	{
		DMibActorPhaseFlag(Destroy) bool m_bDestroyed = false;
		TCLayer<7, int> m_A;
		TCLayer<7, float> m_B;
		TCLayer<7, CBase *> m_C;
		TCLayer<7, TCLayer<7, char>> m_D;
		TCMap<int, TCLayer<7, short>> m_E;
	};
	struct CDerived8 : CBase
	{
		DMibActorPhaseFlag(Destroy) bool m_bDestroyed = false;
		TCLayer<8, int> m_A;
		TCLayer<8, float> m_B;
		TCLayer<8, CBase *> m_C;
		TCLayer<8, TCLayer<8, char>> m_D;
		TCMap<int, TCLayer<8, short>> m_E;
	};
	struct CDerived9 : CBase
	{
		DMibActorPhaseFlag(Destroy) bool m_bDestroyed = false;
		TCLayer<9, int> m_A;
		TCLayer<9, float> m_B;
		TCLayer<9, CBase *> m_C;
		TCLayer<9, TCLayer<9, char>> m_D;
		TCMap<int, TCLayer<9, short>> m_E;
	};
	struct CDerived10 : CBase
	{
		DMibActorPhaseFlag(Destroy) bool m_bDestroyed = false;
		TCLayer<10, int> m_A;
		TCLayer<10, float> m_B;
		TCLayer<10, CBase *> m_C;
		TCLayer<10, TCLayer<10, char>> m_D;
		TCMap<int, TCLayer<10, short>> m_E;
	};
	struct CDerived11 : CBase
	{
		DMibActorPhaseFlag(Destroy) bool m_bDestroyed = false;
		TCLayer<11, int> m_A;
		TCLayer<11, float> m_B;
		TCLayer<11, CBase *> m_C;
		TCLayer<11, TCLayer<11, char>> m_D;
		TCMap<int, TCLayer<11, short>> m_E;
	};
	struct CDerived12 : CBase
	{
		DMibActorPhaseFlag(Destroy) bool m_bDestroyed = false;
		TCLayer<12, int> m_A;
		TCLayer<12, float> m_B;
		TCLayer<12, CBase *> m_C;
		TCLayer<12, TCLayer<12, char>> m_D;
		TCMap<int, TCLayer<12, short>> m_E;
	};
	struct CDerived13 : CBase
	{
		DMibActorPhaseFlag(Destroy) bool m_bDestroyed = false;
		TCLayer<13, int> m_A;
		TCLayer<13, float> m_B;
		TCLayer<13, CBase *> m_C;
		TCLayer<13, TCLayer<13, char>> m_D;
		TCMap<int, TCLayer<13, short>> m_E;
	};
	struct CDerived14 : CBase
	{
		DMibActorPhaseFlag(Destroy) bool m_bDestroyed = false;
		TCLayer<14, int> m_A;
		TCLayer<14, float> m_B;
		TCLayer<14, CBase *> m_C;
		TCLayer<14, TCLayer<14, char>> m_D;
		TCMap<int, TCLayer<14, short>> m_E;
	};
	struct CDerived15 : CBase
	{
		DMibActorPhaseFlag(Destroy) bool m_bDestroyed = false;
		TCLayer<15, int> m_A;
		TCLayer<15, float> m_B;
		TCLayer<15, CBase *> m_C;
		TCLayer<15, TCLayer<15, char>> m_D;
		TCMap<int, TCLayer<15, short>> m_E;
	};
	struct CDerived16 : CBase
	{
		DMibActorPhaseFlag(Destroy) bool m_bDestroyed = false;
		TCLayer<16, int> m_A;
		TCLayer<16, float> m_B;
		TCLayer<16, CBase *> m_C;
		TCLayer<16, TCLayer<16, char>> m_D;
		TCMap<int, TCLayer<16, short>> m_E;
	};
	struct CDerived17 : CBase
	{
		DMibActorPhaseFlag(Destroy) bool m_bDestroyed = false;
		TCLayer<17, int> m_A;
		TCLayer<17, float> m_B;
		TCLayer<17, CBase *> m_C;
		TCLayer<17, TCLayer<17, char>> m_D;
		TCMap<int, TCLayer<17, short>> m_E;
	};
	struct CDerived18 : CBase
	{
		DMibActorPhaseFlag(Destroy) bool m_bDestroyed = false;
		TCLayer<18, int> m_A;
		TCLayer<18, float> m_B;
		TCLayer<18, CBase *> m_C;
		TCLayer<18, TCLayer<18, char>> m_D;
		TCMap<int, TCLayer<18, short>> m_E;
	};
	struct CDerived19 : CBase
	{
		DMibActorPhaseFlag(Destroy) bool m_bDestroyed = false;
		TCLayer<19, int> m_A;
		TCLayer<19, float> m_B;
		TCLayer<19, CBase *> m_C;
		TCLayer<19, TCLayer<19, char>> m_D;
		TCMap<int, TCLayer<19, short>> m_E;
	};
	struct CDerived20 : CBase
	{
		DMibActorPhaseFlag(Destroy) bool m_bDestroyed = false;
		TCLayer<20, int> m_A;
		TCLayer<20, float> m_B;
		TCLayer<20, CBase *> m_C;
		TCLayer<20, TCLayer<20, char>> m_D;
		TCMap<int, TCLayer<20, short>> m_E;
	};
	struct CDerived21 : CBase
	{
		DMibActorPhaseFlag(Destroy) bool m_bDestroyed = false;
		TCLayer<21, int> m_A;
		TCLayer<21, float> m_B;
		TCLayer<21, CBase *> m_C;
		TCLayer<21, TCLayer<21, char>> m_D;
		TCMap<int, TCLayer<21, short>> m_E;
	};
	struct CDerived22 : CBase
	{
		DMibActorPhaseFlag(Destroy) bool m_bDestroyed = false;
		TCLayer<22, int> m_A;
		TCLayer<22, float> m_B;
		TCLayer<22, CBase *> m_C;
		TCLayer<22, TCLayer<22, char>> m_D;
		TCMap<int, TCLayer<22, short>> m_E;
	};
	struct CDerived23 : CBase
	{
		DMibActorPhaseFlag(Destroy) bool m_bDestroyed = false;
		TCLayer<23, int> m_A;
		TCLayer<23, float> m_B;
		TCLayer<23, CBase *> m_C;
		TCLayer<23, TCLayer<23, char>> m_D;
		TCMap<int, TCLayer<23, short>> m_E;
	};
	struct CDerived24 : CBase
	{
		DMibActorPhaseFlag(Destroy) bool m_bDestroyed = false;
		TCLayer<24, int> m_A;
		TCLayer<24, float> m_B;
		TCLayer<24, CBase *> m_C;
		TCLayer<24, TCLayer<24, char>> m_D;
		TCMap<int, TCLayer<24, short>> m_E;
	};
	struct CDerived25 : CBase
	{
		DMibActorPhaseFlag(Destroy) bool m_bDestroyed = false;
		TCLayer<25, int> m_A;
		TCLayer<25, float> m_B;
		TCLayer<25, CBase *> m_C;
		TCLayer<25, TCLayer<25, char>> m_D;
		TCMap<int, TCLayer<25, short>> m_E;
	};
	struct CDerived26 : CBase
	{
		DMibActorPhaseFlag(Destroy) bool m_bDestroyed = false;
		TCLayer<26, int> m_A;
		TCLayer<26, float> m_B;
		TCLayer<26, CBase *> m_C;
		TCLayer<26, TCLayer<26, char>> m_D;
		TCMap<int, TCLayer<26, short>> m_E;
	};
	struct CDerived27 : CBase
	{
		DMibActorPhaseFlag(Destroy) bool m_bDestroyed = false;
		TCLayer<27, int> m_A;
		TCLayer<27, float> m_B;
		TCLayer<27, CBase *> m_C;
		TCLayer<27, TCLayer<27, char>> m_D;
		TCMap<int, TCLayer<27, short>> m_E;
	};
	struct CDerived28 : CBase
	{
		DMibActorPhaseFlag(Destroy) bool m_bDestroyed = false;
		TCLayer<28, int> m_A;
		TCLayer<28, float> m_B;
		TCLayer<28, CBase *> m_C;
		TCLayer<28, TCLayer<28, char>> m_D;
		TCMap<int, TCLayer<28, short>> m_E;
	};
	struct CDerived29 : CBase
	{
		DMibActorPhaseFlag(Destroy) bool m_bDestroyed = false;
		TCLayer<29, int> m_A;
		TCLayer<29, float> m_B;
		TCLayer<29, CBase *> m_C;
		TCLayer<29, TCLayer<29, char>> m_D;
		TCMap<int, TCLayer<29, short>> m_E;
	};
	struct CDerived30 : CBase
	{
		DMibActorPhaseFlag(Destroy) bool m_bDestroyed = false;
		TCLayer<30, int> m_A;
		TCLayer<30, float> m_B;
		TCLayer<30, CBase *> m_C;
		TCLayer<30, TCLayer<30, char>> m_D;
		TCMap<int, TCLayer<30, short>> m_E;
	};
	struct CDerived31 : CBase
	{
		DMibActorPhaseFlag(Destroy) bool m_bDestroyed = false;
		TCLayer<31, int> m_A;
		TCLayer<31, float> m_B;
		TCLayer<31, CBase *> m_C;
		TCLayer<31, TCLayer<31, char>> m_D;
		TCMap<int, TCLayer<31, short>> m_E;
	};
	struct CDerived32 : CBase
	{
		DMibActorPhaseFlag(Destroy) bool m_bDestroyed = false;
		TCLayer<32, int> m_A;
		TCLayer<32, float> m_B;
		TCLayer<32, CBase *> m_C;
		TCLayer<32, TCLayer<32, char>> m_D;
		TCMap<int, TCLayer<32, short>> m_E;
	};
	struct CDerived33 : CBase
	{
		DMibActorPhaseFlag(Destroy) bool m_bDestroyed = false;
		TCLayer<33, int> m_A;
		TCLayer<33, float> m_B;
		TCLayer<33, CBase *> m_C;
		TCLayer<33, TCLayer<33, char>> m_D;
		TCMap<int, TCLayer<33, short>> m_E;
	};
	struct CDerived34 : CBase
	{
		DMibActorPhaseFlag(Destroy) bool m_bDestroyed = false;
		TCLayer<34, int> m_A;
		TCLayer<34, float> m_B;
		TCLayer<34, CBase *> m_C;
		TCLayer<34, TCLayer<34, char>> m_D;
		TCMap<int, TCLayer<34, short>> m_E;
	};
	struct CDerived35 : CBase
	{
		DMibActorPhaseFlag(Destroy) bool m_bDestroyed = false;
		TCLayer<35, int> m_A;
		TCLayer<35, float> m_B;
		TCLayer<35, CBase *> m_C;
		TCLayer<35, TCLayer<35, char>> m_D;
		TCMap<int, TCLayer<35, short>> m_E;
	};
	struct CDerived36 : CBase
	{
		DMibActorPhaseFlag(Destroy) bool m_bDestroyed = false;
		TCLayer<36, int> m_A;
		TCLayer<36, float> m_B;
		TCLayer<36, CBase *> m_C;
		TCLayer<36, TCLayer<36, char>> m_D;
		TCMap<int, TCLayer<36, short>> m_E;
	};
	struct CDerived37 : CBase
	{
		DMibActorPhaseFlag(Destroy) bool m_bDestroyed = false;
		TCLayer<37, int> m_A;
		TCLayer<37, float> m_B;
		TCLayer<37, CBase *> m_C;
		TCLayer<37, TCLayer<37, char>> m_D;
		TCMap<int, TCLayer<37, short>> m_E;
	};
	struct CDerived38 : CBase
	{
		DMibActorPhaseFlag(Destroy) bool m_bDestroyed = false;
		TCLayer<38, int> m_A;
		TCLayer<38, float> m_B;
		TCLayer<38, CBase *> m_C;
		TCLayer<38, TCLayer<38, char>> m_D;
		TCMap<int, TCLayer<38, short>> m_E;
	};
	struct CDerived39 : CBase
	{
		DMibActorPhaseFlag(Destroy) bool m_bDestroyed = false;
		TCLayer<39, int> m_A;
		TCLayer<39, float> m_B;
		TCLayer<39, CBase *> m_C;
		TCLayer<39, TCLayer<39, char>> m_D;
		TCMap<int, TCLayer<39, short>> m_E;
	};
	struct CDerived40 : CBase
	{
		DMibActorPhaseFlag(Destroy) bool m_bDestroyed = false;
		TCLayer<40, int> m_A;
		TCLayer<40, float> m_B;
		TCLayer<40, CBase *> m_C;
		TCLayer<40, TCLayer<40, char>> m_D;
		TCMap<int, TCLayer<40, short>> m_E;
	};
	struct CDerived41 : CBase
	{
		DMibActorPhaseFlag(Destroy) bool m_bDestroyed = false;
		TCLayer<41, int> m_A;
		TCLayer<41, float> m_B;
		TCLayer<41, CBase *> m_C;
		TCLayer<41, TCLayer<41, char>> m_D;
		TCMap<int, TCLayer<41, short>> m_E;
	};
	struct CDerived42 : CBase
	{
		DMibActorPhaseFlag(Destroy) bool m_bDestroyed = false;
		TCLayer<42, int> m_A;
		TCLayer<42, float> m_B;
		TCLayer<42, CBase *> m_C;
		TCLayer<42, TCLayer<42, char>> m_D;
		TCMap<int, TCLayer<42, short>> m_E;
	};
	struct CDerived43 : CBase
	{
		DMibActorPhaseFlag(Destroy) bool m_bDestroyed = false;
		TCLayer<43, int> m_A;
		TCLayer<43, float> m_B;
		TCLayer<43, CBase *> m_C;
		TCLayer<43, TCLayer<43, char>> m_D;
		TCMap<int, TCLayer<43, short>> m_E;
	};
	struct CDerived44 : CBase
	{
		DMibActorPhaseFlag(Destroy) bool m_bDestroyed = false;
		TCLayer<44, int> m_A;
		TCLayer<44, float> m_B;
		TCLayer<44, CBase *> m_C;
		TCLayer<44, TCLayer<44, char>> m_D;
		TCMap<int, TCLayer<44, short>> m_E;
	};
	struct CDerived45 : CBase
	{
		DMibActorPhaseFlag(Destroy) bool m_bDestroyed = false;
		TCLayer<45, int> m_A;
		TCLayer<45, float> m_B;
		TCLayer<45, CBase *> m_C;
		TCLayer<45, TCLayer<45, char>> m_D;
		TCMap<int, TCLayer<45, short>> m_E;
	};
	struct CDerived46 : CBase
	{
		DMibActorPhaseFlag(Destroy) bool m_bDestroyed = false;
		TCLayer<46, int> m_A;
		TCLayer<46, float> m_B;
		TCLayer<46, CBase *> m_C;
		TCLayer<46, TCLayer<46, char>> m_D;
		TCMap<int, TCLayer<46, short>> m_E;
	};
	struct CDerived47 : CBase
	{
		DMibActorPhaseFlag(Destroy) bool m_bDestroyed = false;
		TCLayer<47, int> m_A;
		TCLayer<47, float> m_B;
		TCLayer<47, CBase *> m_C;
		TCLayer<47, TCLayer<47, char>> m_D;
		TCMap<int, TCLayer<47, short>> m_E;
	};
	struct CEntry
	{
		int m_Value = 0;
	};
#define DA90DerivedPointers \
	CDerived0 *mp_p0 = nullptr; \
	CDerived1 *mp_p1 = nullptr; \
	CDerived2 *mp_p2 = nullptr; \
	CDerived3 *mp_p3 = nullptr; \
	CDerived4 *mp_p4 = nullptr; \
	CDerived5 *mp_p5 = nullptr; \
	CDerived6 *mp_p6 = nullptr; \
	CDerived7 *mp_p7 = nullptr; \
	CDerived8 *mp_p8 = nullptr; \
	CDerived9 *mp_p9 = nullptr; \
	CDerived10 *mp_p10 = nullptr; \
	CDerived11 *mp_p11 = nullptr; \
	CDerived12 *mp_p12 = nullptr; \
	CDerived13 *mp_p13 = nullptr; \
	CDerived14 *mp_p14 = nullptr; \
	CDerived15 *mp_p15 = nullptr; \
	CDerived16 *mp_p16 = nullptr; \
	CDerived17 *mp_p17 = nullptr; \
	CDerived18 *mp_p18 = nullptr; \
	CDerived19 *mp_p19 = nullptr; \
	CDerived20 *mp_p20 = nullptr; \
	CDerived21 *mp_p21 = nullptr; \
	CDerived22 *mp_p22 = nullptr; \
	CDerived23 *mp_p23 = nullptr; \
	CDerived24 *mp_p24 = nullptr; \
	CDerived25 *mp_p25 = nullptr; \
	CDerived26 *mp_p26 = nullptr; \
	CDerived27 *mp_p27 = nullptr; \
	CDerived28 *mp_p28 = nullptr; \
	CDerived29 *mp_p29 = nullptr; \
	CDerived30 *mp_p30 = nullptr; \
	CDerived31 *mp_p31 = nullptr; \
	CDerived32 *mp_p32 = nullptr; \
	CDerived33 *mp_p33 = nullptr; \
	CDerived34 *mp_p34 = nullptr; \
	CDerived35 *mp_p35 = nullptr; \
	CDerived36 *mp_p36 = nullptr; \
	CDerived37 *mp_p37 = nullptr; \
	CDerived38 *mp_p38 = nullptr; \
	CDerived39 *mp_p39 = nullptr; \
	CDerived40 *mp_p40 = nullptr; \
	CDerived41 *mp_p41 = nullptr; \
	CDerived42 *mp_p42 = nullptr; \
	CDerived43 *mp_p43 = nullptr; \
	CDerived44 *mp_p44 = nullptr; \
	CDerived45 *mp_p45 = nullptr; \
	CDerived46 *mp_p46 = nullptr; \
	CDerived47 *mp_p47 = nullptr;
}
