; Секретная запись внутри локального объекта (пример 14).
; Ожидаемые записи: finding secret_address (store) и finding secret_branch
; (чтение из всего объекта, помеченного консервативной моделью).
define i32 @secret_index_local(i32 %secret) {
entry:
  %slot = alloca i32
  store i32 5, i32* %slot
  %idx = getelementptr i32, i32* %slot, i32 %secret
  store i32 7, i32* %idx
  %val = load i32, i32* %slot
  %cmp = icmp eq i32 %val, 0
  br i1 %cmp, label %then, label %else
then:
  ret i32 1
else:
  ret i32 2
}
