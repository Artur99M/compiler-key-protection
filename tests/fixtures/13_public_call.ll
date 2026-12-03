; Неизвестный вызов без секретных входов (пример 13).
; Ожидаемые записи: нет — вызов не влияет на распределение секретных меток.
declare i32 @public_func(i32)

define i32 @call_public(i32 %secret) {
entry:
  %result = call i32 @public_func(i32 42)
  %cmp = icmp eq i32 %result, 0
  br i1 %cmp, label %then, label %else
then:
  ret i32 1
else:
  ret i32 2
}
