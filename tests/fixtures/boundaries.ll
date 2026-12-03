@global = global i8 0
declare void @llvm.memset.p0.i64(ptr, i8, i64, i1 immarg)
declare ptr @calloc(i64, i64)
declare i64 @write(i32, ptr, i64)
declare i32 @printf(ptr, ...)
declare void @explicit_bzero(ptr, i64)
declare void @llvm.masked.scatter.v2i32.v2p0(<2 x i32>, <2 x ptr>, <2 x i1>)

define void @cleanup(i8 %key, i1 %error) {
    %buf = alloca [4 x i8]
    %second = getelementptr i8, ptr %buf, i64 1
    store i8 %key, ptr %buf
    store i8 %key, ptr %second
    store i8 0, ptr %buf
    br i1 %error, label %early, label %success
early:
    ret void
success:
    call void @explicit_bzero(ptr %second, i64 1)
    ret void
}

define void @safe(i8 %key) {
    %buf = alloca [4 x i8]
    store i8 %key, ptr %buf
    call void @llvm.memset.p0.i64(ptr %buf, i8 0, i64 4, i1 false)
    ret void
}

define void @output(i8 %key, i64 %count, ptr %format) {
    %buf = alloca i8
    store i8 %key, ptr %buf
    store i8 %key, ptr @global
    %n = call i64 @write(i32 1, ptr %buf, i64 %count)
    %r = call i32 (ptr, ...) @printf(ptr %format, i8 %key)
    ret void
}

define ptr @allocate(i64 %key, i64 %unused) {
    %buf = alloca i8, i64 %key
    %p = call ptr @calloc(i64 1, i64 %key)
    ret ptr %p
}

define void @scatter(i1 %key, i64 %address, i32 %value) {
    %p = inttoptr i64 %address to ptr
    %addresses = insertelement <2 x ptr> zeroinitializer, ptr %p, i32 0
    %mask = insertelement <2 x i1> zeroinitializer, i1 %key, i32 0
    %values = insertelement <2 x i32> zeroinitializer, i32 %value, i32 0
    call void @llvm.masked.scatter.v2i32.v2p0(<2 x i32> %values, <2 x ptr> %addresses, <2 x i1> %mask)
    ret void
}

define void @write_after_cleanup(i8 %key) {
    %buf = alloca [4 x i8]
    store i8 %key, ptr %buf
    call void @explicit_bzero(ptr %buf, i64 4)
    store i8 %key, ptr %buf
    ret void
}

define void @write_slot(i32 %index, i8 %value) {
entry:
    %slots = alloca [2 x i8]
    %slot = and i32 %index, 1
    %address = getelementptr [2 x i8], ptr %slots, i32 0, i32 %slot
    store i8 %value, ptr %address
    ret void
}
