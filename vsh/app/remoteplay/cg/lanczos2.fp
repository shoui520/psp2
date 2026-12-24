/* a Lanczos filter of two lobes over 4x4 texels: weight has the outer rows', the corners', the
   middle's and the outer columns' weights, and their sum */
half4 main(float2 texcoord : TEXCOORD0,
	   uniform float2 texSize,
	   uniform float weight[5],
	   uniform sampler2D texture0) : COLOR
{
	float2 texel = 1.0f / texSize;
	half4 color = 0.0h;

	color += tex2D(texture0, texcoord + texel * float2(-1.0f, -1.0f)) * (half)weight[1];
	color += tex2D(texture0, texcoord + texel * float2(0.0f, -1.0f)) * (half)weight[0];
	color += tex2D(texture0, texcoord + texel * float2(1.0f, -1.0f)) * (half)weight[0];
	color += tex2D(texture0, texcoord + texel * float2(2.0f, -1.0f)) * (half)weight[1];
	color += tex2D(texture0, texcoord + texel * float2(-1.0f, 0.0f)) * (half)weight[3];
	color += tex2D(texture0, texcoord) * (half)weight[2];
	color += tex2D(texture0, texcoord + texel * float2(1.0f, 0.0f)) * (half)weight[2];
	color += tex2D(texture0, texcoord + texel * float2(2.0f, 0.0f)) * (half)weight[3];
	color += tex2D(texture0, texcoord + texel * float2(-1.0f, 1.0f)) * (half)weight[3];
	color += tex2D(texture0, texcoord + texel * float2(0.0f, 1.0f)) * (half)weight[2];
	color += tex2D(texture0, texcoord + texel * float2(1.0f, 1.0f)) * (half)weight[2];
	color += tex2D(texture0, texcoord + texel * float2(2.0f, 1.0f)) * (half)weight[3];
	color += tex2D(texture0, texcoord + texel * float2(-1.0f, 2.0f)) * (half)weight[1];
	color += tex2D(texture0, texcoord + texel * float2(0.0f, 2.0f)) * (half)weight[0];
	color += tex2D(texture0, texcoord + texel * float2(1.0f, 2.0f)) * (half)weight[0];
	color += tex2D(texture0, texcoord + texel * float2(2.0f, 2.0f)) * (half)weight[1];
	return color * (half)(1.0f / weight[4]);
}
