; Перенос секрета через арифметику и сравнение (пример 6).
; Ожидаемая находка: secret_branch в условном переходе по результату сравнения,
; которое зависит от секрета, прошедшего через арифметику.
define i32 @arith_compare(i32 %secret, i32 %const) {
entry:
  %sum = add i32 %secret, %const
  %cmp = icmp sgt i32 %sum, 100
  br i1 %cmp, label %then, label %else
then:
  ret i32 1
else:
  ret i32 2
}