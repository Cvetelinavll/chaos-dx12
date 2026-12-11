struct PSInput {
    float4 position : SV_POSITION;
};

cbuffer RootConstants : register(b0) {
    int frameIdx;
    float offsetX;
    float offsetY;
};

float4 main(PSInput input) : SV_TARGET {
     float4 redColor = float4(1.0, 0.0, 0.0, 1.0);
    float4 purpleColor = float4(0.5, 0.0, 0.5, 1.0);

    float4 finalColor = float4(0.0, 0.0, 0.0, 1.0);
    if (frameIdx % 100 >= 0 && frameIdx % 100 <= 50) {
        finalColor = redColor;
    }
    else {
        finalColor = purpleColor;
    }

    return finalColor;
}