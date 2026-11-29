// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 324: stable-members 2-5 in the verification (lines marked // W must
// warn, // C must stay clean).
#include "malterlib-actor-phase.h"
struct CItem { int m_Value = 0; };
namespace NR324
{
	template <typename T> struct TCVector
	{
		T &operator [] (int);
		T const &operator [] (int) const;
		template <typename Q> T const *f_FindOr(Q const &_Query) const;
		T *m_pData;
	};
	template <typename T> struct TCBox { T m_Value; void f_Set(T const &_Value) { m_Value = _Value; } T const &f_Get() const { return m_Value; } };
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: 'm_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but {{.*}}
}

// 2: E's accessor test is the credit side's (canGiveBack).
struct CQuery { CItem m_Like; };
struct CFinder
{
	DMibReturnsPart(mp_Items) CItem const *fp_Find(CQuery const &_Query) const { return mp_Items.f_FindOr(_Query); } // W the query can be handed back
// CHECK-MESSAGES: :[[@LINE-1]]:86: warning: 'fp_Find' is declared to return a part of what it is given ({{.*}}
	DMibReturnsPart(mp_Items) CItem const *fp_FindInt(int const &_Key) const { return mp_Items.f_FindOr(_Key); } // C
	NR324::TCVector<CItem> mp_Items;
};

// 4: `_p[i]` as `*(_p + i)`, a tracked local stepped, the explicit object.
int const *fg_Second(DMibReturnsPart() int const *_p) { return &_p[1]; } // C
int const &fg_SecondRef(DMibReturnsPart() int const *_p) { return _p[1]; } // C
int const *fg_Stepped(DMibReturnsPart() int const *_p)
{
	int const *p = _p;
	++p;
	p += 2;
	return p; // C
}
struct CHolder
{
	DMibReturnsPart() CItem const &f_Item(this CHolder const &Self) { return Self.m_Item; } // C
	DMibReturnsPart(m_Item) CItem const &f_Member(this CHolder const &Self) { return Self.m_Item; } // C
	CItem m_Item;
};

// 3 and 5 on DMibSetInConstructor members.
struct CState { DMibSetInConstructor int m_Fixed = 0; };
template <class T> void fg_Reset(T &_Value) { _Value = T{}; } // W (audit of the differential) generic code
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'm_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but {{.*}}
template <class T> void fg_Assign(T &_To, T const &_From) { _To = _From; } // W (audit of the differential) generic code
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: 'm_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but {{.*}}
template <class T, int t_Count> struct TCArray
{
	T m_Data[t_Count];
	void f_Fill(T const &_Value) { for (auto &Each : m_Data) Each = _Value; } // W (audit of the differential) generic code, also through a deduced `auto &`
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: 'm_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but {{.*}}
};
struct CCow
{
	char const *f_GetStr() const;
	char *f_GetStr(); // detaches: a change on what isn't a declared owner
};
struct CActorHolds : CActor
{
	void f_Generic()
	{
		fg_Reset(mp_State); // C (audit of the differential: reported in the instantiated body) handed to generic code
		fg_Assign(mp_State, CState{}); // C (audit of the differential: reported in the instantiated body)
		mp_Box.f_Set(CState{}); // C (audit of the differential: reported in the instantiated body) a non-const member function of a holder of the annotated member's type
		mp_States.f_Fill(CState{}); // C (audit of the differential: reported in the instantiated body)
		CState Local;
		fg_Reset(Local); // C its own
		(void)mp_Box.f_Get(); // C const
	}
	// 5: the const twin only on a declared owner.
	char const *f_Cow() { return mp_Cow.f_GetStr(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'mp_Cow' is declared to change only while its object is made{{.*}}
	int f_Owner() { return mp_Values[0]; } // C a declared owner's accessor with a const twin
	CState mp_State;
	NR324::TCBox<CState> mp_Box;
	TCArray<CState, 2> mp_States;
	DMibSetInConstructor CCow mp_Cow;
	DMibSetInConstructor NR324::TCVector<int> mp_Values;
};

// Static storage given through a template's reference parameter, which the
// language binds only to an object with static storage duration.
struct CSubquery { int m_Value = 0; };
inline CSubquery const gc_Subquery{1};
struct CPredicate { DMibStaticStorage CSubquery const *m_pSubquery = nullptr; };
template <auto &tf_Subquery> CPredicate fg_MakePredicate() { return {.m_pSubquery = &tf_Subquery}; } // C
inline CPredicate g_Predicate = fg_MakePredicate<gc_Subquery>();
