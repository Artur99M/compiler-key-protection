define i32 @choose(i1 %flag, i32 %value) {
    %out = select i1 %flag, i32 %value, i32 1
    ret i32 %out
}

define void @dispatch(i1 %flag, ptr %left, ptr %right) {
    %callback = select i1 %flag, ptr %left, ptr %right
    call void %callback()
    ret void
}

define void @put(ptr %out, i1 %value) {
    store i1 %value, ptr %out
    ret void
}

define void @forward(ptr %out, i1 %value) {
    call void @put(ptr %out, i1 %value)
    ret void
}

define void @check_output(i1 %key, i1 %public) {
    %out = alloca i1
    %other = alloca i1
    store i1 false, ptr %other
    call void @forward(ptr %out, i1 %key)
    %v = load i1, ptr %out
    br i1 %v, label %next, label %done
next:
    %untouched = load i1, ptr %other
    br i1 %untouched, label %done, label %exit
done:
    ret void
exit:
    ret void
}

declare void @llvm.memmove.p0.p0.i64(ptr, ptr, i64, i1 immarg)
declare void @llvm.memcpy.p0.p0.i64(ptr, ptr, i64, i1 immarg)

define void @copy(i64 %len, ptr %out, ptr %in) {
    call void @llvm.memmove.p0.p0.i64(ptr %out, ptr %in, i64 %len, i1 false)
    call void @llvm.memcpy.p0.p0.i64(ptr %out, ptr %in, i64 %len, i1 false)
    ret void
}
