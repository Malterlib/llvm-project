// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// The causes the third audit found, closed by construction (the restructure:
// one classification of every node, one comparison of types position by
// position, one initialization routine for every call, template arguments
// from the converted ones, every unevaluated operand), and the decisions with
// it: 3c without store tracking, a mask moved by a shift isn't a tag.
#include "malterlib-cast-away-const.h"

// A1: a bit cast compares the positions inside records and arrays, in both
// directions.
struct SP { CEntry **m_pp; };
struct SPC { CEntry const **m_pp; };
struct SN1 { CEntry *m_p; };
struct SU1 { umint m_Bits; };
void fg_BitCasts(SP _s, CEntry **_pp, CEntry const *_pC, umint _Bits, SP _sN)
{
	*std::bit_cast<SPC>(_s).m_pp = &gc_Entry; // W const added below through a struct
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is added here below a level that isn't const, through which a pointer to const can be stored where a pointer to non-const is read back; make the{{.*}}
	CEntry **Arr[1] = {_pp};
	*std::bit_cast<SPC>(Arr).m_pp = &gc_Entry; // W of an array
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is added here below a level that isn't const, through which a pointer to const can be stored where a pointer to non-const is read back; make the{{.*}}
	*__builtin_bit_cast(SPC, Arr).m_pp = &gc_Entry; // W the builtin
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is added here below a level that isn't const, through which a pointer to const can be stored where a pointer to non-const is read back; make the{{.*}}
	std::bit_cast<SN1>(_pC).m_p->m_Value = 1; // W a pointer to const read back as a record's pointer to non-const
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: the bytes of a pointer to const are copied here into a pointer, a pointer to non-const; copy into a pointer to const{{.*}}
	std::bit_cast<SN1>(_Bits).m_p->m_Value = 1; // W an integer read back as a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: a pointer to non-const is made here from '_Bits', an integer that isn't declared to hold one (DMibCastsAwayConst), so what it points to may be const; {{.*}}
	std::bit_cast<SN1>((umint)_pC).m_p->m_Value = 1; // W made from a pointer to const
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: const is taken away here from what '_pC' points to, which its callers may give as const; declare '_pC' DMibCastsAwayConst so that they give only what {{.*}}
	std::bit_cast<SN1>(SU1{(umint)_pC}).m_p->m_Value = 1; // W an integer inside a record: unknown
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: a pointer to non-const is made here from an integer, an integer that isn't declared to hold one (DMibCastsAwayConst), so what it points to may be cons{{.*}}
	(void)std::bit_cast<SP>(_sN); // C the same record
	(void)std::bit_cast<SU1>(_sN); // C a pointer read back as an integer: the way back is judged
}

// A2: an array operand of memcpy is the pointer its decay gives.
void fg_Copies(int const *_aC[2])
{
	int const *aC[2] = {&gc_Int, &gc_Int};
	int *aN[2];
	memcpy(aN, aC, sizeof(aN)); // W
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: the bytes of a pointer to const are copied here into a pointer, a pointer to non-const; copy into a pointer to const{{.*}}
	memcpy(aN, _aC, sizeof(aN)); // W
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: the bytes of a pointer to const are copied here into a pointer, a pointer to non-const; copy into a pointer to const{{.*}}
	int *pN;
	memcpy(&pN, aC, sizeof(pN)); // W
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: the bytes of a pointer to const are copied here into a pointer, a pointer to non-const; copy into a pointer to const{{.*}}
	int const *aC2[2];
	memcpy(aC2, aC, sizeof(aC2)); // C no const taken
}

// A3: the C variable arguments of every kind of call.
struct CVar
{
	void f_Var(int, ...);
	static void fs_Var(int, ...);
	CVar(int, ...);
	void operator()(int, ...);
};
void fg_VarArgs(int const *_pC, CVar &_v, int *_pN)
{
	_v.f_Var(1, _pC); // W a member function
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: a pointer to const is given here to the C variable arguments of 'f_Var', which read it back without const; give a pointer to non-const, or declare a p{{.*}}
	CVar::fs_Var(1, _pC); // W a static member
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: a pointer to const is given here to the C variable arguments of 'fs_Var', which read it back without const; give a pointer to non-const, or declare a {{.*}}
	CVar v(1, _pC); // W a constructor
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: a pointer to const is given here to the C variable arguments of 'CVar', which read it back without const; give a pointer to non-const, or declare a pa{{.*}}
	_v(1, _pC); // W a call operator
// CHECK-MESSAGES: :[[@LINE-1]]:8: warning: a pointer to const is given here to the C variable arguments of 'operator()', which read it back without const; give a pointer to non-const, or declar{{.*}}
	auto l = [](int, ...) {};
	l(1, _pC); // W a lambda
// CHECK-MESSAGES: :[[@LINE-1]]:7: warning: a pointer to const is given here to the C variable arguments of 'operator()', which read it back without const; give a pointer to non-const, or declar{{.*}}
	_v.f_Var(1, _pN); // C a pointer to non-const
}

// A4: a class template argument wrapped in an explicit cast.
struct CM { DMibCastsAwayConst umint m_Bits = 0; };
template <umint CM::*t_p>
struct TSet
{
	static void fs_Set(CM &_o) { _o.*t_p = (umint)&gc_Entry; }
};
void fg_Ann(DMibCastsAwayConst int const *_p);
template <void (*t_pFunction)(int const *)>
struct TCUse
{
	static void fs_Call() { t_pFunction(&gc_Int); } // W a const object given to fg_Ann in the instantiations
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: '_p' of 'fg_Ann' is declared DMibCastsAwayConst, so what is given to it may be changed, but here it is given 'gc_Int', which is declared const{{.*}}
};
void fg_Q(CM &_o)
{
	TSet<static_cast<umint CM::*>(&CM::m_Bits)>::fs_Set(_o); // W
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'm_Bits' is declared DMibCastsAwayConst, so what is stored in it is judged where it is stored, but a view of it without const is made here, through wh{{.*}}
	TSet<(umint CM::*)&CM::m_Bits>::fs_Set(_o); // W
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'm_Bits' is declared DMibCastsAwayConst, so what is stored in it is judged where it is stored, but a view of it without const is made here, through wh{{.*}}
	TCUse<static_cast<void (*)(int const *)>(&fg_Ann)>::fs_Call(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: a pointer to 'fg_Ann', which takes the const away from what it is given, can call it with what isn't verified to allow it; call it directly{{.*}}
	TCUse<(void (*)(int const *))&fg_Ann>::fs_Call(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: a pointer to 'fg_Ann', which takes the const away from what it is given, can call it with what isn't verified to allow it; call it directly{{.*}}
}

// A5: an explicit specialization named as a template argument.
template <typename T>
void fg_Spec(T const *);
template <>
void fg_Spec<int>(DMibCastsAwayConst int const *_p) { const_cast<int *>(_p)[0] = 1; } // C its own parameter
template <typename T>
void fg_Primary(DMibCastsAwayConst T const *_p) { const_cast<T *>(_p)[0] = T(); } // C
template <auto tf_p>
void fg_CallP() { tf_p(&gc_Int); } // W a const object given to the annotated parameter in the instantiations
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: '_p' of 'fg_Primary' is declared DMibCastsAwayConst, so what is given to it may be changed, but here it is given 'gc_Int', which is declared const{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:24: warning: '_p' of 'fg_Spec<int>' is declared DMibCastsAwayConst, so what is given to it may be changed, but here it is given 'gc_Int', which is declared const{{.*}}
void fg_Specs()
{
	fg_CallP<&fg_Spec<int>>(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: a pointer to 'fg_Spec<int>', which takes the const away from what it is given, can call it with what isn't verified to allow it; call it directly{{.*}}
	fg_CallP<&fg_Primary<int>>(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: a pointer to 'fg_Primary', which takes the const away from what it is given, can call it with what isn't verified to allow it; call it directly{{.*}}
}

// A6: 3c without store tracking: a function that makes a narrow integer
// from a pointer has every narrow integer judged as one of unknown origin.
struct CSmall { unsigned m_Id = 0; };
struct SPair { unsigned m_A, m_B; };
void fg_Narrow(int const *_pC)
{
	CSmall Agg{(unsigned)(umint)_pC};
	*(int *)(umint)Agg.m_Id = 1; // W aggregate initialization
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: a pointer to non-const is made here from 'm_Id', an integer that isn't declared to hold one (DMibCastsAwayConst), so what it points to may be const; d{{.*}}
	CSmall D = {.m_Id = (unsigned)(umint)_pC};
	*(int *)(umint)D.m_Id = 1; // W designated
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: a pointer to non-const is made here from 'm_Id', an integer that isn't declared to hold one (DMibCastsAwayConst), so what it points to may be const; d{{.*}}
	CSmall A2;
	A2 = CSmall{(unsigned)(umint)_pC};
	*(int *)(umint)A2.m_Id = 1; // W whole-object assignment
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: a pointer to non-const is made here from 'm_Id', an integer that isn't declared to hold one (DMibCastsAwayConst), so what it points to may be const; d{{.*}}
	unsigned Arr[1];
	Arr[0] = (unsigned)(umint)_pC;
	*(int *)(umint)Arr[0] = 1; // W array element
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: a pointer to non-const is made here from an integer, an integer that isn't declared to hold one (DMibCastsAwayConst), so what it points to may be cons{{.*}}
	auto [Lo, Hi] = SPair{(unsigned)(umint)_pC, 0};
	*(int *)(umint)Lo = 1; // W structured binding
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: a pointer to non-const is made here from 'Lo', an integer that isn't declared to hold one (DMibCastsAwayConst), so what it points to may be const; dec{{.*}}
	unsigned L = 0;
	unsigned *pS = &L;
	*pS = (unsigned)(umint)_pC;
	*(int *)(umint)*pS = 1; // W through a pointer local
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: a pointer to non-const is made here from an integer, an integer that isn't declared to hold one (DMibCastsAwayConst), so what it points to may be cons{{.*}}
	unsigned N = *new unsigned((unsigned)(umint)_pC);
	*(int *)(umint)N = 1; // W initialized from new
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: a pointer to non-const is made here from 'N', an integer that isn't declared to hold one (DMibCastsAwayConst), so what it points to may be const; decl{{.*}}
}
void fg_NarrowAlone(int _FD, unsigned _Id)
{
	*(int *)(umint)_FD = 1; // C a narrow integer in a function that makes none from a pointer
	*(int *)(umint)_Id = 1; // C
}

// C1: noexcept and requires operands aren't evaluated.
template <typename T>
void fg_FreeT(DMibCastsAwayConst T const *_p);
template <auto tf_p>
void fg_UseNamed() { tf_p(&gc_Int); }
void fg_Unevaluated()
{
	(void)noexcept(fg_UseNamed<&fg_FreeT<int>>()); // C
	if constexpr (requires { fg_UseNamed<&fg_FreeT<char>>(); }) // C
		;
	(void)sizeof(fg_UseNamed<&fg_FreeT<long>>, 0); // C
}

// The minor (c): a call through `(*f)` or `(&f)` calls it.
void fg_Called()
{
	int Local = 0;
	(*fg_Ann)(&Local); // C
	(&fg_Ann)(&Local); // C
}

// Tags: a mask moved by a shift or a multiplication isn't a tag.
void fg_Tags(int const *_pC, int *_pN)
{
	*(int *)(((umint)_pC & 0xFFF) | (umint)_pN | ((((umint)_pC >> 12) & 0xFFF) << 12)) = 1; // W shifted pieces of _pC beside _pN
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: a pointer to non-const is made here from an integer made from more than one pointer, so what it points to can't be told; make it from one pointer, or {{.*}}
	*(int *)(((umint)_pC & 0xFFF) | ((umint)_pN >> 63 >> 1) | ((((umint)_pC >> 12) & 0xFFF) << 12)) = 1; // W beside a zeroed _pN
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: a pointer to non-const is made here from an integer made from more than one pointer, so what it points to can't be told; make it from one pointer, or {{.*}}
	*(int *)(((umint)_pC & 0xFFF) + ((((umint)_pC >> 12) & 0xFFF) * 4096)) = 1; // W by multiplication
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from what '_pC' points to, which its callers may give as const; declare '_pC' DMibCastsAwayConst so that they give only what {{.*}}
	*(int *)(((umint)_pC & 1) | (umint)_pN) = 1; // C the tag-merge idiom
}

// A bit cast or a typed copy that fills a member declared so from other
// bytes stores into it unjudged.
struct CB { DMibCastsAwayConst umint m_Bits = 0; DMibCastsAwayConst CEntry const *m_p = nullptr; };
struct CRaw { umint m_U; CEntry const *m_P; };
void fg_Filled(CB const &_b)
{
	CB s = std::bit_cast<CB>(CRaw{(umint)&gc_Entry, &gc_Entry}); // W
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'm_Bits' is declared DMibCastsAwayConst, so what is stored in it is judged where it is stored, but a view of it without const is made here, through wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:9: warning: 'm_p' is declared DMibCastsAwayConst, so what is stored in it is judged where it is stored, but a view of it without const is made here, through which{{.*}}
	(void)s;
	CB t = std::bit_cast<CB>(_b); // C the same members
	(void)t;
}

// Not classified: an asm statement given a pointer to const.
void fg_Asm(int const *_pC, int *_pN)
{
	asm volatile("" : : "r"(_pC) : "memory"); // W
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: a pointer to const is given here to GCCAsmStmt, which the check doesn't analyse, so what it does with its const can't be told; give it a pointer to no{{.*}}
	asm volatile("" : : "r"(_pN) : "memory"); // C
}
