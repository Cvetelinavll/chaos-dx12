#pragma once
#include <string>
#include <wrl.h>
#include <d3dx12.h>
#include <dxgi1_4.h>
#include <d3d12.h>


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
    void prepareForRayTracing();
    void renderFrameWithSwapChain(const FrameData& frameData);
    void stopRendering();

    UINT getWidth() const;
    UINT getHeight() const;
    UINT64 getFrameIdx() const;

    const std::wstring& getAdapterName() const;
private:
    void createDevice();
    void createCommandsManagers();
    void createSwapChain(HWND windowHandle);
    void createDescriptorHeapForSwapChain();
    void createRenderTargetViewFromSwapChain();
    void createFence();
    void createVertexBuffer();
    void createRootSignature();
    void createGlobalRootSignature();
    void createRayTracingPipelineState();
    void createRayTracingShaderTexture();
    void createShaderBindingTable();
    void createPipelineState();
    void createViewport();

    void frameBegin();
    void waitForGPU();
    void frameEnd();

    void enableDebugLayer();

    D3D12_RAYTRACING_TIER getRayTracingTier() const;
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
};