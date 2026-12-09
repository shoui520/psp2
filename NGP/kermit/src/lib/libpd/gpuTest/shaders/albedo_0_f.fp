half4 main(
	float2 vTexCoord : TEXCOORD0,
	uniform sampler2D albedoTex : TEXUNIT0) : COLOR
{
	half4 col = tex2D<half4>(albedoTex, vTexCoord);
	return half4(col.rgb, 0.5h);
}
