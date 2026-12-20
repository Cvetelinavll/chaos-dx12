#pragma once
#include <string>
#include <vector>
#include <wrl.h>
#include <d3d12.h>
#include <d3dx12.h>
#include <dxgi1_4.h>
#include <dxcapi.h>


using Microsoft::WRL::ComPtr;

struct FrameData
{
    float offsetX = 0.f; 
    float offsetY = 0.f;
};

class Renderer 
{
public:
    void prepareForRendering(HWND hwnd);
    void renderFrameWithSwapChain(const FrameData& frameData);
    void toggleRenderMode();
    bool isRayTracing() const;
    void stopRendering();

    UINT getWidth() const;
    UINT getHeight() const;
    UINT64 getFrameIdx() const;

    const std::wstring& getAdapterName() const;
private:
    void enableDebugLayer();
    void createDevice();
    D3D12_RAYTRACING_TIER getRayTracingTier() const;
    void createCommandsManagers();
    void createSwapChain(HWND windowHandle);
    void createDescriptorHeapForSwapChain();
    void createRenderTargetViewFromSwapChain();
    void createFence();

    void createVertexBuffer();
    void createRootSignature();
    void createPipelineState();
    void createViewport();

    void prepareForRayTracing();
    void createGlobalRootSignature();
    void createRayTracingPipelineState();
    ComPtr<IDxcBlob> compileShader(const std::wstring& fileName, const std::wstring& entryPoint, const std::wstring& target);
    D3D12_STATE_SUBOBJECT createRayGenLibSubObject();
    D3D12_STATE_SUBOBJECT createMissLibSubObject();
    D3D12_STATE_SUBOBJECT createShaderConfigSubObject();
    D3D12_STATE_SUBOBJECT createPipelineConfigSubObject();
    D3D12_STATE_SUBOBJECT createGlobalRootSignatureSubObject();
    void createRayTracingShaderTexture();
    void createShaderBindingTable();
    void createSBTUploadHeap(const UINT sbtSize);
    void createSBTDefaultHeap(const UINT sbtSize);
    void copySBTDataToUploadHeap(const void* rayGenID);
    void copySBTDataToDefaultHeap();
    void prepareDispatchRaysDesc(const UINT sbtSize);

    void frameBegin();
    void renderRasterizedFrame(const FrameData& frameData);
    void renderRayTracedFrame();
    void frameEnd();
    void waitForGPU();
private:
    template <typename T>
    using ComPtr = Microsoft::WRL::ComPtr<T>;

    static const UINT width = 800;
    static const UINT height = 600;
    static const UINT swapChainBuffersCount = 2;
    static const UINT verticesCount = 3;

    std::wstring adapterName;

    ComPtr<IDXGIFactory4> factory = nullptr;
    ComPtr<IDXGIAdapter1> adapter = nullptr;
    ComPtr<ID3D12Device5> device = nullptr;

    ComPtr<ID3D12CommandQueue> commandQueue = nullptr;
    ComPtr<ID3D12CommandAllocator> commandAllocator = nullptr;
    ComPtr<ID3D12GraphicsCommandList4> commandList = nullptr;

    ComPtr<IDXGISwapChain3> swapChain;
    UINT backBufferIdx = 0;

    ComPtr<ID3D12DescriptorHeap> rtvHeap=nullptr;
    ComPtr<ID3D12Resource> renderTargets[swapChainBuffersCount];
    D3D12_CPU_DESCRIPTOR_HANDLE rtvHandles[swapChainBuffersCount] = {};
    UINT rtvDescriptorSize = 0;

    ComPtr<ID3D12Fence> fence = nullptr;
    Microsoft::WRL::Wrappers::Event fenceEvent;
    UINT64 fenceValue = 1;

    struct Vertex
    {
        float x;
        float y;
    };

    ComPtr<ID3D12Resource> uploadVertexBuffer;
    ComPtr<ID3D12Resource> vertexBuffer;
    D3D12_VERTEX_BUFFER_VIEW vertexBufferView = {};

    ComPtr<ID3D12RootSignature> rootSignature;

    ComPtr<ID3D12PipelineState> pipelineState;

    D3D12_VIEWPORT viewport = {};
    D3D12_RECT scissorRect = {};

    UINT64 frameIndex = 0;
    const float greenColor[4] = {0.f,0.5f,0.f,1.f};

    ComPtr<ID3D12Resource> raytracingOutput;
    ComPtr<ID3D12DescriptorHeap> uavHeap;
    ComPtr<ID3D12RootSignature> globalRootSignature;

    DxcCreateInstanceProc dxcCreateInstance = nullptr;
    ComPtr<IDxcBlob> rayGenBlob;
    ComPtr<IDxcBlob> missBlob;
    D3D12_EXPORT_DESC rayGenExportDesc = {};
    D3D12_DXIL_LIBRARY_DESC rayGenLib = {};
    D3D12_EXPORT_DESC missExportDesc = {};
    D3D12_DXIL_LIBRARY_DESC missLib = {};
    D3D12_RAYTRACING_SHADER_CONFIG shaderConfig = {};
    D3D12_RAYTRACING_PIPELINE_CONFIG pipelineConfig = {};
    D3D12_GLOBAL_ROOT_SIGNATURE globalRootSigDesc = {};
    ComPtr<ID3D12StateObject> rtStateObject;

    ComPtr<ID3D12Resource> sbtUploadBuff;
    ComPtr<ID3D12Resource> sbtDefaultBuff;
    D3D12_DISPATCH_RAYS_DESC raysDesc = {};

    bool useRayTracing = true;
};