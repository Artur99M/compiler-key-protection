; Перенос секрета через llvm.memcpy между локальными объектами (пример 16).
; Ожидаемые записи: finding secret_branch, ограничений нет.
declare void @llvm.memcpy.p0.p0.i64(ptr noalias nocapture writeonly,
                                    ptr noalias nocapture readonly, i64, i1 immarg)

define i32 @memcpy_secret(i32 %secret) {
entry:
  %src = alloca i32
  %dst = alloca i32
  store i32 %secret, i32* %src
  call void @llvm.memcpy.p0.p0.i64(ptr %dst, ptr %src, i64 4, i1 false)
  %val = load i32, i32* %dst
  %cmp = icmp eq i32 %val, 0
  br i1 %cmp, label %then, label %else
then:
  ret i32 1
else:
  ret i32 2
}
