half4 main(float2 texcoord : TEXCOORD0,
	   uniform sampler2D texture0) : COLOR
{
	return tex2D(texture0, texcoord);
}
