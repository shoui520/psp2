half4 main(
	half2 iTexUV : TEXCOORD0,
	uniform sampler2D Tex0,
	uniform half4 Color) : COLOR
{
	return Color * tex2D<half4>(Tex0, iTexUV);
}
