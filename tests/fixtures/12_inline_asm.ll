; Произвольная ассемблерная вставка (пример 12).
; Ожидаемые записи: constraint inline_asm и finding secret_branch по результату asm.
define i32 @asm_secret(i32 %secret) {
entry:
  %out = call i32 asm "mov $1, $0", "=r,r"(i32 %secret)
  %cmp = icmp eq i32 %out, 0
  br i1 %cmp, label %then, label %else
then:
  ret i32 1
else:
  ret i32 2
}
