struct VSInput {
    float2 position : POSITION;
};

struct PSInput {
    float4 position : SV_POSITION;
};

cbuffer RootConstants: register(b0){
    int frameIdx;
    float offsetX;
    float offsetY;
}

PSInput VSMain(VSInput inputVertex) {
    PSInput output;

    float STEP=0.01f;
    float angle= (float)frameIdx*STEP;
    float cosA=cos(angle);
    float sinA=sin(angle);

    float2 pos=inputVertex.position;
    float2 rotated;

    rotated.x = pos.x * cosA - pos.y * sinA;
    rotated.y = pos.x * sinA + pos.y * cosA;

    float2 offsetPos;
    offsetPos.x = rotated.x + offsetX;
    offsetPos.y = rotated.y + offsetY;

    output.position = float4(offsetPos, 0.0f, 1.0f);
    return output;
}