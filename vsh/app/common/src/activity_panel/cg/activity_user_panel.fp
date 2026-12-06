half4 main(float4 texcoord0 : TEXCOORD0,
	   float2 texcoord1 : TEXCOORD1,
	   uniform half4 Color,
	   uniform sampler2D Texture0,
	   uniform sampler2D Texture1,
	   uniform sampler2D Texture2) : COLOR
{
	half4 baseTex = tex2D(Texture0, texcoord0.xy);
	half4 maskTex = tex2D(Texture1, texcoord1);
	half4 overTex = tex2D(Texture2, texcoord0.zw);
	half3 rgb = lerp(baseTex.rgb * Color.rgb, overTex.rgb, overTex.a);
	return half4(rgb, baseTex.a * maskTex.a * Color.a);
}
