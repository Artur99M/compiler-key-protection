; Перенос секрета через цепочку преобразований типов и freeze (пример 17).
; Ожидаемые записи: finding secret_branch, ограничений нет.
@public_global = global i32 0

define i32 @cast_chain(i32 %secret) {
entry:
  %wide = zext i32 %secret to i64
  %base = ptrtoint i32* @public_global to i64
  %sum = add i64 %wide, %base
  %back = trunc i64 %sum to i32
  %frozen = freeze i32 %back
  %cmp = icmp eq i32 %frozen, 0
  br i1 %cmp, label %then, label %else
then:
  ret i32 1
else:
  ret i32 2
}
