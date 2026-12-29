half4 main(
	half2 vDir : TEXCOORD0,
	half2 vOne : TEXCOORD1,
	uniform float2 uBaseUV,
	uniform float2 uBaseTex,
	uniform float2 uAspectRate,
	uniform float2 uFactorUV,
	uniform sampler2D uTexture) : COLOR
{
	if (isnan(vDir.y) || uBaseTex.y <= 0.0f || uBaseTex.x <= 0.0f)
		return half4(0.0h, 0.0h, 0.0h, 1.0h);
	half phi = atan2(vDir.x, 1.0h);
	half theta = atan2(vDir.y, length(half2(vDir.x, 1.0h)));
	half u = phi * (1.0h / (2.0h * 3.14159265h)) + 0.5h;
	if (u > (half)(uBaseUV.x + uBaseTex.x) || u < (half)uBaseUV.x)
		return half4(0.0h, 0.0h, 0.0h, 1.0h);
	half v = -theta * (1.0h / 3.14159265h) + 0.5h;
	if (v > (half)(uBaseUV.y + uBaseTex.y) || v < (half)uBaseUV.y)
		return half4(0.0h, 0.0h, 0.0h, 1.0h);
	half2 uv = half2(u - (half)uBaseUV.x, v - (half)uBaseUV.y) / (half2)uBaseTex + (half2)uFactorUV;
	float2 fuv = (float2)uv * uAspectRate;
	if (fuv.y > 1.0f || fuv.y < 0.0f || fuv.x > 1.0f || fuv.x < 0.0f)
		return half4(0.0h, 0.0h, 0.0h, 1.0h);
	return tex2D<half4>(uTexture, (half2)fuv * vOne);
}
