; Цикл с phi (пример 8).
; Ожидаемая находка: secret_branch в условии выхода из цикла, которое зависит
; от секрета, прошедшего через phi.
define i32 @loop_phi(i32 %secret, i32 %limit) {
entry:
  br label %loop
loop:
  %i = phi i32 [ 0, %entry ], [ %i.next, %loop ]
  %sum = phi i32 [ %secret, %entry ], [ %sum.next, %loop ]
  %i.next = add i32 %i, 1
  %sum.next = add i32 %sum, %i
  ; условие выхода зависит от секрета через phi-значение %sum
  %cond = icmp slt i32 %sum.next, %limit
  br i1 %cond, label %loop, label %exit
exit:
  ret i32 %sum.next
}