half4 main(float4 texcoord0 : TEXCOORD0,
	   float2 texcoord1 : TEXCOORD1,
	   uniform half4 Color,
	   uniform float4 maskUVBoarder,
	   uniform float4 maskUVScale,
	   uniform sampler2D Texture0,
	   uniform sampler2D Texture1,
	   uniform sampler2D Texture2) : COLOR
{
	float2 uv = texcoord1;
	float2 center = uv - float2(0.5, 0.5);
	float2 absCenter = abs(center);
	float2 scaled = (absCenter <= maskUVBoarder.xy)
		? absCenter * maskUVScale.xy
		: (absCenter - maskUVBoarder.xy) * maskUVScale.zw + float2(0.5, 0.5) - maskUVBoarder.xy * maskUVScale.xy;
	float2 maskUV = float2(0.5, 0.5) + sign(center) * scaled;

	half4 baseTex = tex2D(Texture0, texcoord0.xy);
	half4 maskTex = tex2D(Texture1, maskUV);
	half4 overTex = tex2D(Texture2, texcoord0.zw);
	half3 rgb = lerp(baseTex.rgb * Color.rgb, overTex.rgb, overTex.a);
	return half4(rgb, baseTex.a * maskTex.a * Color.a);
}
