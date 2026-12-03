; Секретный адрес, полученный преобразованием целого в указатель (пример 18).
; Ожидаемые записи: две finding secret_address (load и store), ограничений нет.
define i32 @inttoptr_address(i64 %secret) {
entry:
  %addr = inttoptr i64 %secret to i32*
  store i32 1, i32* %addr
  %value = load i32, i32* %addr
  ret i32 %value
}
