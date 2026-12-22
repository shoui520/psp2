half4 main(float2 texcoord : TEXCOORD0,
	   half alpha : TEXCOORD1,
	   uniform half4 Color,
	   uniform sampler2D Texture0) : COLOR
{
	return Color * half4(1, 1, 1, alpha) * tex2D(Texture0, texcoord);
}
