float4 main(
	float4 vPos : TEXCOORD0,
	float4 vNormal : TEXCOORD1,
	float4 vColor : TEXCOORD2,
	float vFog : TEXCOORD3,
	uniform float3 lpos,
	uniform float3 epos,
	uniform float3 ac,
	uniform float3 lac,
	uniform float3 ldc,
	uniform float3 lsc,
	uniform float lka,
	uniform float lkb,
	uniform float lkc,
	uniform float3 mec,
	uniform float3 mac,
	uniform float3 mdc,
	uniform float3 msc,
	uniform float mk,
	uniform float3 fc,
	uniform float fge) : COLOR
{
	float3 N = normalize(vNormal.xyz);
	float3 Lvec = lpos - vPos.xyz;
	float dist = length(Lvec);
	float3 L = Lvec / dist;
	float diff = max(dot(N, L), 0.0f);

	float3 V = normalize(epos - vPos.xyz);
	float3 H = normalize(L + V);
	float spec = (diff > 0.0f) ? pow(max(dot(N, H), 0.0f), mk) : 0.0f;

	float atten = clamp(1.0f / (lka + lkb * dist + lkc * dist * dist), 0.0f, 1.0f);
	float3 light = (mec + mac * ac) + atten * (mac * lac + mdc * ldc * diff + msc * lsc * spec);

	float4 base = float4(light, 1.0f);
	float4 c = base * base * base * base;
	float4 outColor = vColor * c;

	if (fge == 1.0f) {
		outColor = float4(outColor.rgb * vFog + fc * (1.0f - vFog), 1.0f);
	}
	return outColor;
}
