float2 main(
	float2 vColor : TEXCOORD0,
	uniform float3x3 mKRInv,
	uniform float2 vTopLeft,
	uniform float2 vImageSize,
	uniform float fScale) : COLOR
{
	float2 pt = vColor * vImageSize + vTopLeft;
	float x = pt.x / fScale;
	float y = pt.y / fScale;
	float sinX = sin(x);
	float cosX = cos(x);
	float sinY = sin(y);
	float cosY = cos(y);
	float3 dir = float3(sinY * sinX, -cosY, sinY * cosX);
	float3 mapped = mul(mKRInv, dir);
	if (mapped.z > 0.0f)
		return float2(mapped.x / mapped.z, mapped.y / mapped.z);
	return float2(-1.0f, -1.0f);
}
