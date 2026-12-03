// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs -fno-objc-arc

// Objective-C++ (after the fourth audit): DMibCastsAwayConst on a parameter of
// an Objective-C method or of a block is a misuse, reported at the
// declaration: a message or a block's call isn't judged at what it gives it,
// so the annotation credits nothing in the body. And the type table's
// Objective-C object pointer level (type1, type2 of the table-driven gate).
#include "malterlib-cast-away-const.h"

#define DObjCCastsAwayConst __attribute__((annotate("malterlib-casts-away-const")))

__attribute__((objc_root_class))
@interface CObj
- (void)f_Take:(int const *) DObjCCastsAwayConst _p; // W
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: '_p' is declared DMibCastsAwayConst, but it is a parameter of an Objective-C method, whose messages aren't judged at what they give it, which is a mis{{.*}}
- (void)f_Plain:(int const *)_p; // C
@end

void fg_Messages(CObj *_pObj)
{
	int Local = 0;
	[_pObj f_Take:&gc_Int]; // C the misuse is reported at the declaration
	[_pObj f_Plain:&Local]; // C
}

@implementation CObj
- (void)f_Take:(int const *) DObjCCastsAwayConst _p // W
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: '_p' is declared DMibCastsAwayConst, but it is a parameter of an Objective-C method, whose messages aren't judged at what they give it, which is a mis{{.*}}
{
	*const_cast<int *>(_p) = 1; // W credits nothing
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from what '_p' points to, which its callers may give as const; declare '_p' DMibCastsAwayConst so that they give only what ma{{.*}}
}
- (void)f_Plain:(int const *)_p
{
	(void)_p;
}
@end

void fg_Blocks()
{
	void (^Block)(int const *) = ^(DMibCastsAwayConst int const *_p) { // W a block's parameter
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: '_p' is declared DMibCastsAwayConst, but it is a parameter of a block, whose calls aren't judged at what they give it, which is a misuse: it credits n{{.*}}
		*const_cast<int *>(_p) = 1; // W credits nothing
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: const is taken away here from what '_p' points to, which its callers may give as const; declare '_p' DMibCastsAwayConst so that they give only what ma{{.*}}
	};
	Block(&gc_Int);
}

// The Objective-C object pointer as the pointer whose pointee loses const
// (type1) and as the pointer at level one of a level-two removal (type2).
void fg_TypeObjCObjectPointer(CObj const *_p, DMibCastsAwayConst CObj const *_q, CObj const **_pp, DMibCastsAwayConst CObj const **_qq)
{
	CObj *p = (CObj *)_p; // W [type1:ObjCObjectPointer]
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: const is taken away here from what '_p' points to, which its callers may give as const; declare '_p' DMibCastsAwayConst so that they give only what ma{{.*}}
	CObj *q = (CObj *)_q; // C [type1:ObjCObjectPointer]
	*(CObj **)_pp = nullptr; // W [type2:ObjCObjectPointer]
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from what '_pp' points to, which its callers may give as const; declare '_pp' DMibCastsAwayConst so that they give only what {{.*}}
	*(CObj **)_qq = nullptr; // C [type2:ObjCObjectPointer]
	(void)p, (void)q;
}
