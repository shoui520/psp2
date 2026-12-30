half4 main(
	half3 vDir : TEXCOORD0,
	uniform sampler2D uTexture) : COLOR
{
	if (isnan(vDir.y))
		return half4(0.0, 0.0, 0.0, 0.0);
	half phi = atan2(vDir.z, vDir.x);
	half theta = atan2(vDir.y, sqrt(vDir.x * vDir.x + vDir.z * vDir.z));
	half2 uv = half2(0.5h, 0.5h);
	uv.x += phi / (2.0h * 3.14159265h);
	uv.y -= theta / 3.14159265h;
	return tex2D<half4>(uTexture, uv * 12.0h);
}
