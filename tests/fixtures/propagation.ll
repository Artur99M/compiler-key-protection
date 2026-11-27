declare i1 @llvm.expect.i1(i1, i1)
declare void @llvm.memset.p0.i64(ptr, i8, i64, i1 immarg)

define void @hint(i1 %s) {
    %v = call i1 @llvm.expect.i1(i1 %s, i1 false)
    br i1 %v, label %a, label %b
a:
    ret void
b:
    ret void
}

define void @lanes(i1 %s) {
    %v = insertelement <2 x i1> zeroinitializer, i1 %s, i32 0
    %v2 = extractelement <2 x i1> %v, i32 0
    br i1 %v2, label %a, label %b
a:
    ret void
b:
    ret void
}

define void @alias(i1 %s, i1 %public) {
    %p = alloca i1
    %q = alloca i1
    store i1 false, ptr %q
    store i1 %s, ptr %p
    %r = select i1 %public, ptr %p, ptr %q
    %v = load i1, ptr %r
    br i1 %v, label %a, label %b
a:
    ret void
b:
    ret void
}

define void @fill(i8 %s) {
    %p = alloca i8
    call void @llvm.memset.p0.i64(ptr %p, i8 %s, i64 1, i1 false)
    ret void
}

define void @length(i1 %s) {
    %p = alloca i8
    store i8 0, ptr %p
    %n = zext i1 %s to i64
    call void @llvm.memset.p0.i64(ptr %p, i8 1, i64 %n, i1 false)
    %v = load i8, ptr %p
    %flag = icmp ne i8 %v, 0
    br i1 %flag, label %a, label %b
a:
    ret void
b:
    ret void
}
