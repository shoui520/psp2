half4 main(
	half2 vDir : TEXCOORD0,
	half2 vOne : TEXCOORD1,
	uniform sampler2D uTexture) : COLOR
{
	if (isnan(vDir.y))
		return half4(0.0h, 0.0h, 0.0h, 0.0h);
	half phi = atan2(vDir.x, 1.0h);
	half theta = atan2(vDir.y, length(half2(vDir.x, 1.0h)));
	half u = phi / (2.0h * 3.14159265h) + 0.5h;
	half v = -theta / 3.14159265h + 0.5h;
	return tex2D<half4>(uTexture, half2(u, v) * vOne);
}
