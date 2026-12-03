; Неизвестный вызов через invoke (пример 15).
; Ожидаемые записи: constraint unknown_call и finding secret_branch.
declare i32 @maybe(i32)
declare i32 @__gxx_personality_v0(...)

define i32 @invoke_secret(i32 %secret) personality ptr @__gxx_personality_v0 {
entry:
  %result = invoke i32 @maybe(i32 %secret)
      to label %normal unwind label %cleanup
normal:
  %cmp = icmp eq i32 %result, 0
  br i1 %cmp, label %then, label %else
then:
  ret i32 1
else:
  ret i32 2
cleanup:
  %lp = landingpad { i8*, i32 } cleanup
  resume { i8*, i32 } %lp
}
