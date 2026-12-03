// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// Decisions 3b and 3c (CONTRACTS §2.12): integer arithmetic in which exactly
// one operand peels to a pointer is that pointer (a tag, an alignment, an
// offset); none or more than one is reported. An integer narrower than a
// pointer can't carry one: accepted.
#include "malterlib-cast-away-const.h"

struct CLink { CLink *m_pNext = nullptr; int m_Value = 0; };

// 3b: one operand peels to a pointer: judged by it.
CLink *fg_Skewed(CLink *_pLink, umint _Skew)
{
	return (CLink *)((umint)_pLink | (_Skew & 1)); // C a tag on a pointer to non-const
}
CLink *fg_SkewedConst(CLink const *_pLink, umint _Skew)
{
	return (CLink *)((umint)_pLink | (_Skew & 1)); // W a tag on a pointer to const: judged by the pointer
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: const is taken away here from what '_pLink' points to, which its callers may give as const; declare '_pLink' DMibCastsAwayConst so that they give only{{.*}}
}
template <typename tf_CToAlign>
tf_CToAlign fg_AlignUp(tf_CToAlign _Mem, umint _Alignment)
{
	return (tf_CToAlign)((((umint)_Mem) + umint(_Alignment - 1)) & (~(umint(_Alignment) - umint(1)))); // C in both instantiations: the one of a pointer to const makes a pointer to const
}
void fg_Align(unsigned char *_pData, unsigned char const *_pConstData, umint _Alignment)
{
	*fg_AlignUp(_pData, _Alignment) = 1;
	(void)fg_AlignUp(_pConstData, _Alignment);
	*(unsigned char *)(((umint)_pConstData + _Alignment) & ~(_Alignment - 1)) = 1; // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from what '_pConstData' points to, which its callers may give as const; declare '_pConstData' DMibCastsAwayConst so that they{{.*}}
	*(unsigned char *)(((umint)_pData + _Alignment) & ~(_Alignment - 1)) = 1; // C
	*(unsigned char *)((umint)_pData + _Alignment * 2) = 1; // C an offset computed from integers
	*(unsigned char *)((umint)_pData - (_Alignment << 1)) = 1; // C
}
struct CTagged
{
	CLink *f_Next() { return (CLink *)(m_NextPtr & (~umint(1))); } // W an integer member that peels to nothing
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: a pointer to non-const is made here from 'm_NextPtr', an integer that isn't declared to hold one (DMibCastsAwayConst), so what it points to may be con{{.*}}
	CLink *f_Untagged(umint _Tag) { return (CLink *)(m_NextPtr & ~_Tag); } // W no operand peels to a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: a pointer to non-const is made here from '_Tag', an integer that isn't declared to hold one (DMibCastsAwayConst), so what it points to may be const; d{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:41: warning: a pointer to non-const is made here from 'm_NextPtr', an integer that isn't declared to hold one (DMibCastsAwayConst), so what it points to may be con{{.*}}
	CLink *f_Declared(umint _Tag) { return (CLink *)(m_DeclaredPtr & ~_Tag); } // C the declared integer is the one pointer operand (STOP 1)
	CLink *f_DeclaredConstant() { return (CLink *)(m_DeclaredPtr & ~umint(1)); } // C a constant tag
	umint m_NextPtr = 0;
	DMibCastsAwayConst umint m_DeclaredPtr = 0;
};

// 3b: more than one operand peels to a pointer.
void fg_TwoPointers(CLink *_pFirst, CLink *_pSecond)
{
	((CLink *)((umint)_pFirst - (umint)_pSecond))->m_Value = 1; // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: a pointer to non-const is made here from an integer made from more than one pointer, so what it points to can't be told; make it from one pointer, or {{.*}}
	((CLink *)(((umint)_pFirst ^ (umint)_pSecond) | 1))->m_Value = 1; // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: a pointer to non-const is made here from an integer made from more than one pointer, so what it points to can't be told; make it from one pointer, or {{.*}}
	((CLink *)((umint)_pFirst + ((umint)_pSecond & 0)))->m_Value = 1; // C a mask below 4096 is a tag (STOP 2)
	((CLink *)((umint)_pFirst + ((umint)_pSecond | 0)))->m_Value = 1; // W both peel
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: a pointer to non-const is made here from an integer made from more than one pointer, so what it points to can't be told; make it from one pointer, or {{.*}}
	(void)(CLink const *)((umint)_pFirst - (umint)_pSecond); // C a pointer to const
}

// A conditional's arms are alternatives, each judged.
void fg_Conditional(bool _bFirst, CLink *_pFirst, CLink *_pSecond, CLink const *_pConst, umint _Tag)
{
	((CLink *)((_bFirst ? (umint)_pFirst : (umint)_pSecond) | _Tag))->m_Value = 1; // C
	((CLink *)((_bFirst ? (umint)_pFirst : (umint)_pConst) | _Tag))->m_Value = 1; // W one arm is a pointer to const
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from what '_pConst' points to, which its callers may give as const; declare '_pConst' DMibCastsAwayConst so that they give on{{.*}}
	((CLink *)(_bFirst ? (umint)_pFirst : _Tag))->m_Value = 1; // W one arm peels to nothing
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: a pointer to non-const is made here from '_Tag', an integer that isn't declared to hold one (DMibCastsAwayConst), so what it points to may be const; d{{.*}}
}

// 3c: an integer narrower than a pointer can't carry one.
int fg_Open();
struct CHandle { int m_FD = 0; unsigned m_Id = 0; umint m_Wide = 0; };
void *fg_Handles(int _FD, CHandle const &_Handle, unsigned _Id)
{
	(void)(void *)(umint)_FD; // C
	((CLink *)(umint)_FD)->m_Value = 1; // C a file descriptor
	((CLink *)(umint)_Handle.m_FD)->m_Value = 1; // C
	((CLink *)_Id)->m_Value = 1; // C a 32-bit id, directly
	((CLink *)(umint)fg_Open())->m_Value = 1; // C a narrow call result
	((CLink *)((umint)_FD << 4))->m_Value = 1; // W arithmetic on a narrow integer isn't one narrow integer (3c made exact)
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: a pointer to non-const is made here from '_FD', an integer that isn't declared to hold one (DMibCastsAwayConst), so what it points to may be const; de{{.*}}
	((CLink *)_Handle.m_Wide)->m_Value = 1; // W a pointer-sized member
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: a pointer to non-const is made here from 'm_Wide', an integer that isn't declared to hold one (DMibCastsAwayConst), so what it points to may be const;{{.*}}
	((CLink *)((umint)_FD + _Handle.m_Wide))->m_Value = 1; // W the pointer-sized operand peels to nothing
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: a pointer to non-const is made here from '_FD', an integer that isn't declared to hold one (DMibCastsAwayConst), so what it points to may be const; de{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:3: warning: a pointer to non-const is made here from 'm_Wide', an integer that isn't declared to hold one (DMibCastsAwayConst), so what it points to may be const;{{.*}}
	((CLink *)((umint)&gc_Int + _FD))->m_Value = 1; // W judged by the pointer to const
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from 'gc_Int', which is declared const, so changing it through what is made here is undefined; declare it without const, or k{{.*}}
	return (void *)(umint)_FD; // C
}
// 3c without store tracking (after the third audit): in a function that makes
// an integer narrower than a pointer from a pointer, or from an integer that
// may hold one, every narrow integer is one of unknown origin.
void fg_Truncates(int _FD)
{
	((CLink *)(umint)(unsigned)(umint)&gc_Int)->m_Value = 1; // W a pointer truncated and widened back is judged by that pointer (3c, after the second audit)
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from 'gc_Int', which is declared const, so changing it through what is made here is undefined; declare it without const, or k{{.*}}
	((CLink *)(umint)_FD)->m_Value = 1; // W this function makes narrow integers from pointers
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: a pointer to non-const is made here from '_FD', an integer that isn't declared to hold one (DMibCastsAwayConst), so what it points to may be const; de{{.*}}
}
void fg_TruncatesLocal(int _FD, int const *_pC)
{
	umint Bits = (umint)_pC; // an integer made from a pointer, held in a local
	unsigned Low = (unsigned)Bits; // narrowed: no store is tracked, so it may be the pointer's
	(void)Low;
	((CLink *)(umint)_FD)->m_Value = 1; // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: a pointer to non-const is made here from '_FD', an integer that isn't declared to hold one (DMibCastsAwayConst), so what it points to may be const; de{{.*}}
}
void fg_TruncatesSize(int _FD, umint _Size)
{
	unsigned Count = (unsigned)_Size; // a pointer-sized integer of unknown origin made narrower, in a function that makes no integer from a pointer
	(void)Count;
	((CLink *)(umint)_FD)->m_Value = 1; // C
}
void fg_NarrowsNarrow(int _FD)
{
	unsigned char Low = (unsigned char)_FD; // narrower from narrow: no pointer
	(void)Low;
	((CLink *)(umint)_FD)->m_Value = 1; // C
}

// The same in a store into an integer declared so and in an argument of an
// integer parameter declared so.
void fg_TakeBits(DMibCastsAwayConst umint _Bits);
struct CStore
{
	void f_Store(CLink *_p, CLink const *_pConst, umint _Tag, int _FD)
	{
		m_Bits = (umint)_p | _Tag; // C
		m_Bits = (umint)_pConst | _Tag; // W
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: const is taken away here from what '_pConst' points to, which its callers may give as const; declare '_pConst' DMibCastsAwayConst so that they give on{{.*}}
		m_Bits = (umint)_p + (umint)_pConst; // W
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: a pointer to non-const is made here from an integer made from more than one pointer, so what it points to can't be told; make it from one pointer, or {{.*}}
		m_Bits = _FD; // C narrow
		m_Bits = _Tag; // W
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: a pointer to non-const is made here from '_Tag', an integer that isn't declared to hold one (DMibCastsAwayConst), so what it points to may be const; d{{.*}}
		fg_TakeBits((umint)_p | _Tag); // C
		fg_TakeBits((umint)_pConst | _Tag); // W
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: '_Bits' of 'fg_TakeBits' is declared DMibCastsAwayConst, so what is given to it may be changed, but here it is given what '_pConst' points to, which '{{.*}}
		fg_TakeBits(_FD); // C narrow
		fg_TakeBits(_Tag); // W
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: '_Bits' of 'fg_TakeBits' is declared DMibCastsAwayConst, so what is given to it may be changed, but here it is given '_Tag', an integer that isn't dec{{.*}}
	}
	DMibCastsAwayConst umint m_Bits = 0;
};

// STOP 2 (decided): an operand whose outermost operation is a mask with an
// integer constant below 4096 is a tag that holds no pointer: the tag-merge
// idiom is judged by the new pointer alone.
static constexpr umint gc_TagMask = 3;
struct CAVLLike
{
	void f_SetNext(CLink *_pNext) { m_pNext = (CLink *)(((umint)m_pNext & 1) | (umint)_pNext); } // C
	void f_SetNextConst(CLink const *_pNext) { m_pNext = (CLink *)(((umint)m_pNext & 1) | (umint)_pNext); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: const is taken away here from what '_pNext' points to, which its callers may give as const; declare '_pNext' DMibCastsAwayConst so that they give only{{.*}}
	void f_SetNamed(CLink *_pNext) { m_pNext = (CLink *)(((umint)m_pNext & gc_TagMask) | (umint)_pNext); } // C a named constant
	void f_SetPlus(CLink *_pNext) { m_pNext = (CLink *)(((umint)m_pNext & 7) + (umint)_pNext); } // C
	void f_Set4096(CLink *_pNext) { m_pNext = (CLink *)(((umint)m_pNext & 4096) | (umint)_pNext); } // W not below 4096: two pointers
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: a pointer to non-const is made here from an integer made from more than one pointer, so what it points to can't be told; make it from one pointer, or {{.*}}
	void f_SetWide(CLink *_pNext) { m_pNext = (CLink *)(((umint)m_pNext & 0xFFFFFFFFFFFF) | (umint)_pNext); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: a pointer to non-const is made here from an integer made from more than one pointer, so what it points to can't be told; make it from one pointer, or {{.*}}
	void f_SetNotOutermost(CLink *_pNext) { m_pNext = (CLink *)((~((umint)m_pNext & 1)) | (umint)_pNext); } // W the mask isn't the operand's outermost operation
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: a pointer to non-const is made here from an integer made from more than one pointer, so what it points to can't be told; make it from one pointer, or {{.*}}
	CLink *f_Untag() const { return (CLink *)((umint)m_pNext & ~umint(1)); } // C the alignment form, judged by the pointer member m_pNext, which points to non-const
	CLink *m_pNext = nullptr;
};
