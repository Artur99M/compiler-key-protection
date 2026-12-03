; Передача секрета через локальную память (пример 9).
; Ожидаемая находка: secret_branch в условном переходе после чтения из
; локального объекта, помеченного секретной записью.
define i32 @local_memory(i32 %secret) {
entry:
  %slot = alloca i32
  store i32 %secret, i32* %slot
  %val = load i32, i32* %slot
  %cmp = icmp eq i32 %val, 0
  br i1 %cmp, label %then, label %else
then:
  ret i32 1
else:
  ret i32 2
}