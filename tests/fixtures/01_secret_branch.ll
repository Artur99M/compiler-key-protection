define i32 @secret_cond(i1 %secret, i1 %public) {
entry:
  br i1 %secret, label %yes, label %no
yes:
  ret i32 1
no:
  ret i32 0
}
