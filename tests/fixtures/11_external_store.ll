; Запись секретного значения во внешнюю память (аргумент-указатель).
; Содержимое внешней памяти вне модели: фиксируется ограничение
; unsupported_memory_access.
define void @secret_to_external(i32 %secret, i32* %out) {
entry:
  store i32 %secret, i32* %out
  ret void
}