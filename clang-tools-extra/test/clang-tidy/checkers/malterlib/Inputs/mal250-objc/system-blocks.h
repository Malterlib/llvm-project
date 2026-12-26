#pragma clang system_header
typedef void (^FBlock)();
extern "C" void sys_Sync(__attribute__((noescape)) FBlock _f);
extern "C" void sys_Async(FBlock _f);
__attribute__((objc_root_class)) @interface CSystem
- (void)each:(__attribute__((noescape)) FBlock)_f;
- (void)later:(FBlock)_f;
- (void)look:(int const *)_p;
- (void)take:(int *)_p;
@end
