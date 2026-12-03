; Перенос секрета через select (пример 7).
; Ожидаемая находка: secret_branch в условном переходе, где условие — результат
; select, зависящий от секрета.
define i32 @select_secret(i32 %secret, i32 %a, i32 %b) {
entry:
  %cond = icmp eq i32 %secret, 0
  %val = select i1 %cond, i32 %a, i32 %b
  %cmp2 = icmp eq i32 %val, 7
  br i1 %cmp2, label %then, label %else
then:
  ret i32 1
else:
  ret i32 2
}