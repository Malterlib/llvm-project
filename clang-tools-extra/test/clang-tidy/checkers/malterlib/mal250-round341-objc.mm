// RUN: %check_clang_tidy -check-suffix=PHASE -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=KEEPS -std=c++23-or-later %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=STORAGE -std=c++23-or-later %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 341, stable-members finding 1: an Objective-C method definition is a
// verification root like a function definition, its blocks and lambdas
// walked as in a function, in every list (lines marked // W must warn in one
// of the checks, // C must stay clean in all).
#include "malterlib-actor-phase.h"
namespace NT { template <typename T> struct TCVector { T &operator [] (int); T const &operator [] (int) const; void f_Clear(); }; }
struct CDescription { int m_Id = 0; };
inline constexpr CDescription gc_Description{1};
void fg_Need(DMibStaticStorage CDescription const *_p);
struct CApp : CPhaseActor
{
	DMibSetInConstructor NT::TCVector<int> m_Fixed;
};
struct CEntry { int m_Value = 0; };
inline CEntry g_Foreign;
namespace NB { template <typename T> struct TCPool { T &f_InsertLast(); T *f_GetFirst(); }; }
struct CPooled : CPhaseActor
{
	DMibActorEntries(Destroy) NB::TCPool<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) CEntry *m_pCurrent = nullptr;
};
struct CF { TCFuture<int> operator()() const; };
void fg_Store(void (^_pBlock)());
struct CPlain { int m_Value; };
CPlain g_Shared;
__attribute__((objc_root_class))
@interface CObject
- (void)f_Reset:(CApp *)_pApp;
- (void)f_Block:(CApp *)_pApp;
- (void)f_Lambda:(CApp *)_pApp;
- (void)f_Static;
- (void)f_Entries:(CPooled *)_pPooled;
- (void)f_Read:(CApp *)_pApp;
@end
@implementation CObject
- (void)f_Reset:(CApp *)_pApp
{
	_pApp->m_Fixed.f_Clear(); // W (not reported by aecc98026695)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:2: warning: 'm_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but {{.*}}
}
- (void)f_Block:(CApp *)_pApp
{
	fg_Store(^{ _pApp->m_Fixed.f_Clear(); }); // W (not reported by aecc98026695)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:14: warning: 'm_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but {{.*}}
}
- (void)f_Lambda:(CApp *)_pApp
{
	[&] { _pApp->m_Fixed.f_Clear(); }(); // W (not reported by aecc98026695)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:8: warning: 'm_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but {{.*}}
}
- (void)f_Static
{
	CDescription Local;
	fg_Need(&Local); // W (not reported by aecc98026695)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:10: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but wha{{.*}}
	fg_Need(&gc_Description); // C
}
- (void)f_Entries:(CPooled *)_pPooled
{
	_pPooled->m_pCurrent = &g_Foreign; // W (not reported by aecc98026695)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:25: warning: 'm_pCurrent' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what {{.*}}
}
- (void)f_Read:(CApp *)_pApp
{
	(void)static_cast<NT::TCVector<int> const &>(_pApp->m_Fixed)[0]; // C
}
@end
// C: a keeper's body letting the callable go into a message, and D: a return
// of what a message gives, both C++ functions in an Objective-C++ file.
@interface CSink
+ (void)f_Take:(CF)_f;
+ (CPlain *)f_Get;
@end
DMibKeepsGivenFunction void fg_Keeper(CF _f) { [CSink f_Take:_f]; } // W (the new engine: not analysed, an Objective-C message)
// CHECK-MESSAGES-KEEPS: :[[@LINE-1]]:48: warning: 'fg_Keeper' is not analysed by the malterlib checks because it uses an Objective-C expression{{.*}}
// CHECK-MESSAGES-PHASE: :[[@LINE-2]]:48: warning: 'fg_Keeper' is not analysed by the malterlib checks because it uses an Objective-C expression that r{{.*}}
DMibReturnsThreadLocal CPlain *fg_ThreadLocal() { return [CSink f_Get]; } // W
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:58: warning: 'fg_ThreadLocal' is not analysed by the malterlib checks because it uses an Objective-C expression t{{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:58: warning: 'fg_ThreadLocal' is not analysed by the malterlib checks because it uses an Objective-C expression t{{.*}}
DMibReturnsThreadLocal CPlain *fg_ThreadLocalBlock() { (void)^{ return &g_Shared; }; return nullptr; } // C a return of the block
