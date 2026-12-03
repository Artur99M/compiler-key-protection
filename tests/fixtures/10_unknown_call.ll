; Неизвестный вызов, приводящий к ограничению анализа (пример 10).
; Ожидаемая находка: constraint unknown_call. Секретный аргумент консервативно
; заражает возвращаемое значение вызова, поэтому последующий переход по
; результату вызова тоже считается секретозависимым (secret_branch).
declare i32 @unknown_func(i32)

define i32 @call_unknown(i32 %secret) {
entry:
  %result = call i32 @unknown_func(i32 %secret)
  %cmp = icmp eq i32 %result, 0
  br i1 %cmp, label %then, label %else
then:
  ret i32 1
else:
  ret i32 2
}