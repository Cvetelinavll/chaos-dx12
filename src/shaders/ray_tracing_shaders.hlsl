RaytracingAccelerationStructure sceneBVHAccStruct : register(t0);
RWTexture2D<float4> frameTexture : register(u0);

struct RayPayload
{
    float4 pixelColor;
};

[shader("raygeneration")]
void rayGen()
{
    uint2 pixelRasterCoords = DispatchRaysIndex().xy;
    uint2 frameSize = DispatchRaysDimensions().xy;

    float2 pixelCenter = (float2(pixelRasterCoords) + 0.5) / float2(frameSize);
    float2 ndc = float2(pixelCenter.x * 2.0 - 1.0, 1.0 - pixelCenter.y * 2.0);
    float aspectRatio = float(frameSize.x) / float(frameSize.y);

    RayDesc cameraRay;
    cameraRay.Origin = float3(0.f, 0.f, 5.f);
    cameraRay.Direction = normalize(float3(ndc.x * aspectRatio, ndc.y, -1.0));
    cameraRay.TMin = 0.001;
    cameraRay.TMax = 10000.0;

    RayPayload rayPayload;
    rayPayload.pixelColor = float4(0.0, 0.0, 0.0, 1.0);

    TraceRay(
        sceneBVHAccStruct,
        RAY_FLAG_NONE, 0xFF, 0, 1, 0,
        cameraRay, rayPayload
    );

    frameTexture[pixelRasterCoords] = rayPayload.pixelColor;
}

[shader("miss")]
void miss(inout RayPayload rayPayload)
{
    rayPayload.pixelColor = float4(0.4, 0.4, 0.4, 1.0);
}

[shader("closesthit")]
void closestHit(
    inout RayPayload rayPayload,
    in BuiltInTriangleIntersectionAttributes attr
)
{
    const float4 palette[10] =
    {
        float4(1.0f, 0.0f, 0.0f, 1.0f),
        float4(0.0f, 1.0f, 0.0f, 1.0f),
        float4(0.0f, 0.0f, 1.0f, 1.0f),
        float4(1.0f, 1.0f, 0.0f, 1.0f),
        float4(1.0f, 0.0f, 1.0f, 1.0f),
        float4(0.0f, 1.0f, 1.0f, 1.0f),
        float4(1.0f, 1.0f, 1.0f, 1.0f),
        float4(0.0f, 0.0f, 0.0f, 1.0f),
        float4(1.0f, 0.5f, 0.0f, 1.0f),
        float4(0.0f, 0.5f, 0.0f, 1.0f)
    };

    uint triIdx = PrimitiveIndex();
    rayPayload.pixelColor = palette[triIdx % 10];
}