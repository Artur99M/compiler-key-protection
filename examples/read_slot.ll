define i8 @read_slot(i32 %index, i8 %value) {
entry:
    %slots = alloca [2 x i8]
    store [2 x i8] [i8 11, i8 22], ptr %slots
    %slot = and i32 %index, 1
    %address = getelementptr [2 x i8], ptr %slots, i32 0, i32 %slot
    %byte = load i8, ptr %address
    %result = xor i8 %byte, %value
    ret i8 %result
}
