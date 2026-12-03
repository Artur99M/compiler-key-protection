; Чтение массива по секретному индексу (пример 4).
; Ожидаемая находка: secret_address в load по адресу, производному от секрета.
define i32 @secret_index(i32 %secret, i32* %base) {
entry:
  ; индекс производен от секрета
  %idx = getelementptr inbounds i32, i32* %base, i32 %secret
  %tmp = load i32, i32* %idx
  ret i32 %tmp
}