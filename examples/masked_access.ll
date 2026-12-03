declare <4 x i32> @llvm.masked.gather.v4i32.v4p0(<4 x ptr>, <4 x i1>, <4 x i32>)

define <4 x i32> @read_lanes(i1 %key, <4 x ptr> %addresses) {
    %mask = insertelement <4 x i1> zeroinitializer, i1 %key, i32 0
    %values = call <4 x i32> @llvm.masked.gather.v4i32.v4p0(<4 x ptr> %addresses, <4 x i1> %mask, <4 x i32> zeroinitializer)
    ret <4 x i32> %values
}
