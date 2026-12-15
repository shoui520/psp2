float4 main(
	float2 vTexcoord : TEXCOORD0,
	uniform sampler2D uTexture) : COLOR
{
	return tex2D(uTexture, vTexcoord);
}
