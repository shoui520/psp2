/* the mean of the four texels a pixel covers */
half4 main(float2 texcoord : TEXCOORD0,
	   uniform float2 texSize,
	   uniform sampler2D texture0) : COLOR
{
	float2 texel = 1.0f / texSize;
	half4 color = tex2D(texture0, texcoord);

	color += tex2D(texture0, texcoord + texel * float2(0.0f, 1.0f));
	color += tex2D(texture0, texcoord + texel * float2(1.0f, 0.0f));
	color += tex2D(texture0, texcoord + texel * float2(1.0f, 1.0f));
	return color * 0.25h;
}
