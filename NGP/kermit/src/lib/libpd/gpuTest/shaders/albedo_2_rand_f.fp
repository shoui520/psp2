half4 main(
	float2 vTexCoord : TEXCOORD0,
	uniform sampler2D albedoTex : TEXUNIT0) : COLOR
{
	float2 uv = float2(
		fmod(vTexCoord.x * 24036584.0f, 4253.0f) / 4253.0f,
		fmod(vTexCoord.y * 20996012.0f, 3217.0f) / 3217.0f);
	half4 col = tex2D<half4>(albedoTex, uv);
	return half4(col.rgb, 0.5h);
}
