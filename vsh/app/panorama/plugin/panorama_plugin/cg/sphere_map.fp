half4 main(
	half3 vDir : TEXCOORD0,
	uniform half2 uBaseUV,
	uniform half2 uBaseTex,
	uniform half2 uAspectRate,
	uniform half2 uFactorUV,
	uniform sampler2D uTexture) : COLOR
{
	if (isnan(vDir.y))
		return half4(0.0h, 0.0h, 0.0h, 1.0h);
	if (uBaseTex.x <= 0.0f || uBaseTex.y <= 0.0f)
		return half4(0.0h, 0.0h, 0.0h, 1.0h);
	half phi = atan2(vDir.z, vDir.x);
	half theta = atan2(vDir.y, sqrt(vDir.x * vDir.x + vDir.z * vDir.z));
	half u = phi * (1.0h / (2.0h * 3.14159265h)) + 0.5h;
	if (u < (half)uBaseUV.x || u > (half)(uBaseUV.x + uBaseTex.x))
		return half4(0.0h, 0.0h, 0.0h, 1.0h);
	half v = -theta * (1.0h / 3.14159265h) + 0.5h;
	if (v < (half)uBaseUV.y || v > (half)(uBaseUV.y + uBaseTex.y))
		return half4(0.0h, 0.0h, 0.0h, 1.0h);
	half2 uv = (half2(u, v) - uBaseUV) / uBaseTex;
	uv -= 0.5h;
	half2 fuv = uv * uAspectRate + 0.5h;
	if (fuv.x < 0.0f || fuv.x > 1.0f || fuv.y < 0.0f || fuv.y > 1.0f)
		return half4(0.0h, 0.0h, 0.0h, 1.0h);
	return tex2D<half4>(uTexture, (half2)fuv * uFactorUV);
}
