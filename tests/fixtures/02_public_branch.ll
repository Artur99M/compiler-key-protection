; Переход по публичному аргументу (пример 2).
; Ожидаемая находка: нет зависимостей.
define i32 @public_cond(i32 %secret, i32 %pub) {
entry:
  %cmp = icmp eq i32 %pub, 0
  br i1 %cmp, label %then, label %else
then:
  ret i32 1
else:
  ret i32 2
}