; switch по секретному значению (пример 3).
; Ожидаемая находка: secret_switch в switch i32 %0.
define void @secret_switch(i32 %secret) {
entry:
  switch i32 %secret, label %default [
    i32 0, label %case0
    i32 1, label %case1
  ]
case0:
  ret void
case1:
  ret void
default:
  ret void
}