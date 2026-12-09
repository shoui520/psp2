__nativecolor __regformat unsigned char4 main(
	__regformat unsigned char4 fragColor : FRAGCOLOR,
	float2 vTexCoord : TEXCOORD0,
	uniform sampler2D tex : TEXUNIT0)
{
	float4 c = tex2D(tex, vTexCoord);
	unsigned char4 src = (unsigned char4)(float4(c.rgb, 0.002f) * 255.0f);
	return __fastblend(
		src,
		fragColor,
		__BLEND_OP_ADD,
		__BLEND_FACTOR_SRC1_ALPHA,
		__BLEND_FACTOR_ONE_MINUS_SRC1_ALPHA,
		__BLEND_OP_ADD,
		__BLEND_FACTOR_SRC1_ALPHA,
		__BLEND_FACTOR_ONE_MINUS_SRC1_ALPHA);
}
