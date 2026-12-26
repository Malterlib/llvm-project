; RUN: llc -mtriple=aarch64-pc-windows-msvc -verify-machineinstrs -o - %s | FileCheck %s

; A catch handler returns the address where the function continues in x0. When the
; last block of the handler has only one instruction before the epilogue, the
; address still has to be set after that instruction, which may clobber or read x0.

declare i32 @__CxxFrameHandler3(...)
declare void @may_throw()
declare i1 @cond()
declare void @work()
declare void @note()
declare i32 @value()
declare i1 @try()
declare float @get()
declare void @sleep(float)

; The last block of the handler is only a call.
define void @call_after_if() personality ptr @__CxxFrameHandler3 {
; CHECK-LABEL: "?catch$2@?0?call_after_if@4HA":
; CHECK:         tbz w0, #0, [[LAST:.LBB[0-9_]+]]
; CHECK:         bl work
; CHECK-NEXT:  [[LAST]]:
; CHECK-NEXT:    bl note
; CHECK-NEXT:    adrp x0, [[TARGET:.LBB[0-9_]+]]
; CHECK-NEXT:    add x0, x0, [[TARGET]]
; CHECK-NEXT:    .seh_startepilogue
; CHECK-NEXT:    ldp x29, x30, [sp], #16
; CHECK-NEXT:    .seh_save_fplr_x 16
; CHECK-NEXT:    .seh_endepilogue
; CHECK-NEXT:    ret
entry:
  invoke void @may_throw()
          to label %exit unwind label %dispatch

dispatch:
  %switch = catchswitch within none [label %catch] unwind to caller

catch:
  %pad = catchpad within %switch [ptr null, i32 64, ptr null]
  %c = call i1 @cond() [ "funclet"(token %pad) ]
  br i1 %c, label %then, label %last

then:
  call void @work() [ "funclet"(token %pad) ]
  br label %last

last:
  call void @note() [ "funclet"(token %pad) ]
  catchret from %pad to label %exit

exit:
  ret void
}

; The last block of the handler is only a store of a value that is in x0.
define i32 @store_after_if() personality ptr @__CxxFrameHandler3 {
; CHECK-LABEL: "?catch$3@?0?store_after_if@4HA":
; CHECK:         bl value
; CHECK:         stur w0, [x29, #-4]
; CHECK-NEXT:    adrp x0, [[TARGET:.LBB[0-9_]+]]
; CHECK-NEXT:    add x0, x0, [[TARGET]]
; CHECK-NEXT:    .seh_startepilogue
; CHECK-NEXT:    ldp x29, x30, [sp], #16
; CHECK-NEXT:    .seh_save_fplr_x 16
; CHECK-NEXT:    .seh_endepilogue
; CHECK-NEXT:    ret
entry:
  invoke void @may_throw()
          to label %exit unwind label %dispatch

dispatch:
  %switch = catchswitch within none [label %catch] unwind to caller

catch:
  %pad = catchpad within %switch [ptr null, i32 64, ptr null]
  %c = call i1 @cond() [ "funclet"(token %pad) ]
  br i1 %c, label %then, label %last

then:
  %v = call i32 @value() [ "funclet"(token %pad) ]
  br label %last

last:
  %chosen = phi i32 [ %v, %then ], [ 1, %catch ]
  catchret from %pad to label %exit

exit:
  %result = phi i32 [ %chosen, %last ], [ 0, %entry ]
  ret i32 %result
}

; The last block of the outer handler is where the inner one continues.
define void @call_after_nested() personality ptr @__CxxFrameHandler3 {
; CHECK-LABEL: "?catch$3@?0?call_after_nested@4HA":
; CHECK:         bl work
; CHECK:       $ehgcr_{{[0-9_]+}}:
; CHECK-NEXT:    bl note
; CHECK-NEXT:    adrp x0, [[TARGET:.LBB[0-9_]+]]
; CHECK-NEXT:    add x0, x0, [[TARGET]]
; CHECK-NEXT:    .seh_startepilogue
; CHECK-NEXT:    ldp x29, x30, [sp], #16
; CHECK-NEXT:    .seh_save_fplr_x 16
; CHECK-NEXT:    .seh_endepilogue
; CHECK-NEXT:    ret
entry:
  invoke void @may_throw()
          to label %exit unwind label %dispatch

dispatch:
  %switch = catchswitch within none [label %catch] unwind to caller

catch:
  %pad = catchpad within %switch [ptr null, i32 64, ptr null]
  invoke void @work() [ "funclet"(token %pad) ]
          to label %last unwind label %inner.dispatch

inner.dispatch:
  %inner.switch = catchswitch within %pad [label %inner.catch] unwind to caller

inner.catch:
  %inner.pad = catchpad within %inner.switch [ptr null, i32 64, ptr null]
  catchret from %inner.pad to label %last

last:
  call void @note() [ "funclet"(token %pad) ]
  catchret from %pad to label %exit

exit:
  ret void
}

; The function continues in a loop; the argument of the call is chosen by a
; condition, so that the last block is only the call again.
define i1 @retry(ptr %tries) personality ptr @__CxxFrameHandler3 {
; CHECK-LABEL: "?catch${{[0-9]+}}@?0?retry@4HA":
; CHECK:         bl get
; CHECK:         bl sleep
; CHECK-NEXT:    adrp x0, [[TARGET:.LBB[0-9_]+]]
; CHECK-NEXT:    add x0, x0, [[TARGET]]
; CHECK-NEXT:    .seh_startepilogue
; CHECK-NEXT:    ldp x29, x30, [sp], #16
; CHECK-NEXT:    .seh_save_fplr_x 16
; CHECK-NEXT:    .seh_endepilogue
; CHECK-NEXT:    ret
entry:
  br label %loop

loop:
  %r = invoke i1 @try()
          to label %exit unwind label %dispatch

dispatch:
  %switch = catchswitch within none [label %catch] unwind to caller

catch:
  %pad = catchpad within %switch [ptr null, i32 64, ptr null]
  %n = load i32, ptr %tries, align 4
  %dec = add nsw i32 %n, -1
  store i32 %dec, ptr %tries, align 4
  %zero = icmp eq i32 %dec, 0
  br i1 %zero, label %last, label %more

more:
  %v = call float @get() [ "funclet"(token %pad) ]
  br label %last

last:
  %seconds = phi float [ %v, %more ], [ 1.000000e+00, %catch ]
  call void @sleep(float %seconds) [ "funclet"(token %pad) ]
  catchret from %pad to label %loop

exit:
  ret i1 %r
}
