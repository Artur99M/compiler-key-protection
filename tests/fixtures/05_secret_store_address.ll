; Запись по секретозависимому адресу (пример 5).
; Ожидаемая находка: secret_address в store по адресу, производному от секрета.
define void @secret_store(i32 %secret, i32* %base) {
entry:
  %idx = getelementptr inbounds i32, i32* %base, i32 %secret
  store i32 42, i32* %idx
  ret void
}