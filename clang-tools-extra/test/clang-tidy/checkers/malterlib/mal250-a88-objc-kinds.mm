// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs -fblocks -fobjc-exceptions -fobjc-arc

// Assignment 88 item 2 (the third real-code audit's A24 and E22): every Objective-C expression kind clang has is
// classified in one switch; the literals (array, dictionary, boxed, string, selector, protocol, boolean) and message
// sends with any arguments (an out-parameter under ARC, `&pError`) are lowered as calls of code that isn't known, given
// their elements, keys and values, boxed value, receiver and arguments: no function that uses them is refused, and
// what they are given is judged as given to code that isn't known. Lines marked W must warn, C must stay clean.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
using CMap = TCMap<NMib::NStr::CStr, int>;
typedef unsigned long NSUInteger;
@interface NSObject
@end
@interface NSNumber : NSObject
+ (NSNumber *)numberWithInt:(int)value;
@end
@interface NSString : NSObject
@end
@interface NSArray : NSObject
+ (instancetype)arrayWithObjects:(const id[])objects count:(NSUInteger)cnt;
- (unsigned long)countByEnumeratingWithState:(void *)state objects:(id __unsafe_unretained *)buffer count:(unsigned long)len;
@end
@interface NSDictionary : NSObject
+ (instancetype)dictionaryWithObjects:(const id[])objects forKeys:(const id[])keys count:(NSUInteger)cnt;
@end
@interface NSValue : NSObject
+ (NSValue *)valueWithPointer:(const void *)pointer;
@end
@protocol PProbe
@end
@interface NSError : NSObject
@end
@interface CMachine : NSObject
- (bool)requestStopWithError:(NSError **)error;
@end
CMachine *g_pMachine;
bool fg_Pick(id _Object);

struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) CMap mp_Items;

	void f_OutParameter()
	{
		NSError *pError = nullptr;
		[g_pMachine requestStopWithError:&pError];
		mp_Items.f_Clear(); // W: analysed, not refused
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	}
	void f_ArrayLoop()
	{
		for (id Object in @[@1, @2])
		{
			(void)Object;
			mp_Items.f_Clear(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		}
	}
	void f_Literals()
	{
		id Array = @[@"a", @1];
		id Dictionary = @{@"k" : @(2)};
		(void)__objc_yes;
		(void)Array;
		(void)Dictionary;
		(void)@selector(count);
		(void)@protocol(PProbe);
		(void)@encode(int);
		mp_Items.f_Clear(); // W: analysed, not refused
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	}
	void f_BoxedRead()
	{
		int Count = 3;
		id Boxed = @(Count); // C: a number, by value
		(void)Boxed;
	}
	DMibActorPhase(Destroy) TCFuture<int> fp_Destroy() override
	{
		for (id Object in @[@1])
		{
			(void)Object;
			mp_Items.f_Clear(); // C: in its phase
		}
		co_return 0;
	}
};
