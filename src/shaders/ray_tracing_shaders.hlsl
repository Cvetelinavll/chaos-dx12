RWTexture2D<float4> frameTexture : register(u0);

struct RayPayload 
{
    float4 color;
};

[shader("raygeneration")]
void rayGen() 
{
    uint2 pixelRasterCoords = DispatchRaysIndex().xy;
    uint2 frameSize = DispatchRaysDimensions().xy;

    float2 pixelCenter = (float2(pixelRasterCoords) + 0.5) / float2(frameSize);
    float2 ndc = float2(pixelCenter.x * 2.0 - 1.0, 1.0 - pixelCenter.y * 2.0);
    float aspectRatio = float(frameSize.x) / float(frameSize.y);

    float3 rayDir = normalize(float3(ndc.x * aspectRatio, ndc.y, -1.0));

    frameTexture[pixelRasterCoords] = float4(rayDir * 0.5 + 0.5, 1.0);
}

[shader("miss")]
void miss(inout RayPayload payload) 
{
    payload.color = float4(0.0, 1.0, 0.0, 1.0);
}