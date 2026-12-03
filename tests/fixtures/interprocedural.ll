declare void @external(i32)

define void @entry(i32 %secret, i32 %public) {
    call void @forward(i32 %secret, i32 0)
    call void @external(i32 %secret)
    ret void
}

define void @forward(i32 %first, i32 %second) {
    %cond = icmp eq i32 %second, 0
    br i1 %cond, label %recurse, label %done
recurse:
    call void @forward(i32 %second, i32 %first)
    br label %done
done:
    ret void
}

define void @through_memory(i32 %secret) {
    %slot = alloca i32
    store i32 %secret, ptr %slot
    call void @read_slot(ptr %slot)
    ret void
}

define void @read_slot(ptr %slot) {
    %value = load i32, ptr %slot
    %cond = icmp eq i32 %value, 0
    br i1 %cond, label %zero, label %nonzero
zero:
    ret void
nonzero:
    ret void
}
