#include "Renderer.h"
#include "SceneLoader.h"
#include <iostream>
#include <cassert>
#include "CompiledShaders/ConstColor.hlsl.h"
#include "CompiledShaders/ConstColorVS.hlsl.h"
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "d3d12.lib")

static std::wstring getExeDirectory()
{
	wchar_t path[MAX_PATH];
	GetModuleFileNameW(nullptr, path, MAX_PATH);
	std::wstring dir(path);
	return dir.substr(0, dir.find_last_of(L"\\/") + 1);
}

void Renderer::prepareForRendering(HWND hwnd)
{
	enableDebugLayer();
	createDevice();
	createCommandsManagers();
	createSwapChain(hwnd);
	createDescriptorHeapForSwapChain();
	createRenderTargetViewFromSwapChain();
	createFence();
	createVertexBuffer();
	createRootSignature();
	createPipelineState();
	createViewport();
	prepareForRayTracing();
}

void Renderer::prepareForRayTracing()
{
	createRayTracingShaderTexture();
	createAccelerationStructures();
	createGlobalRootSignature();
	createRayTracingPipelineState();
	createShaderBindingTable();
}

void Renderer::createGlobalRootSignature()
{
	D3D12_DESCRIPTOR_RANGE ranges[2] = {};

	ranges[0].RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
	ranges[0].NumDescriptors = 1;
	ranges[0].BaseShaderRegister = 0;
	ranges[0].RegisterSpace = 0;
	ranges[0].OffsetInDescriptorsFromTableStart = D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND;

	ranges[1].RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_UAV;
	ranges[1].NumDescriptors = 1;
	ranges[1].BaseShaderRegister = 0;
	ranges[1].RegisterSpace = 0;
	ranges[1].OffsetInDescriptorsFromTableStart = D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND;

	D3D12_ROOT_PARAMETER rootParam = {};
	rootParam.ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
	rootParam.ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;
	rootParam.DescriptorTable.NumDescriptorRanges = 2;
	rootParam.DescriptorTable.pDescriptorRanges = ranges;

	D3D12_ROOT_SIGNATURE_DESC rootSigDesc = {};
	rootSigDesc.NumParameters = 1;
	rootSigDesc.pParameters = &rootParam;
	rootSigDesc.NumStaticSamplers = 0;
	rootSigDesc.pStaticSamplers = nullptr;
	rootSigDesc.Flags = D3D12_ROOT_SIGNATURE_FLAG_NONE;

	ComPtr<ID3DBlob> sigBlob;
	ComPtr<ID3DBlob> errorBlob;
	HRESULT hr = D3D12SerializeRootSignature(&rootSigDesc, D3D_ROOT_SIGNATURE_VERSION_1, &sigBlob, &errorBlob);
	assert(SUCCEEDED(hr));

	hr = device->CreateRootSignature(0, sigBlob->GetBufferPointer(), sigBlob->GetBufferSize(), IID_PPV_ARGS(&globalRootSignature));
	assert(SUCCEEDED(hr));
}

void Renderer::createRayTracingPipelineState()
{
	D3D12_STATE_SUBOBJECT rayGenLibSubobject = createRayGenLibSubObject();
	D3D12_STATE_SUBOBJECT closestHitLibSubobject = createClosestHitLibSubObject();
	D3D12_STATE_SUBOBJECT missLibSubobject = createMissLibSubObject();
	D3D12_STATE_SUBOBJECT shaderConfigSubobject = createShaderConfigSubObject();
	D3D12_STATE_SUBOBJECT pipelineConfigSubobject = createPipelineConfigSubObject();
	D3D12_STATE_SUBOBJECT rootSigSubobject = createGlobalRootSignatureSubObject();
	D3D12_STATE_SUBOBJECT hitGroupSubobject = createHitGroupSubObject();

	std::vector<D3D12_STATE_SUBOBJECT> subobjects = {
		rayGenLibSubobject,
		closestHitLibSubobject,
		missLibSubobject,
		shaderConfigSubobject,
		pipelineConfigSubobject,
		rootSigSubobject,
		hitGroupSubobject
	};

	D3D12_STATE_OBJECT_DESC rtpsoDesc = {};
	rtpsoDesc.Type = D3D12_STATE_OBJECT_TYPE_RAYTRACING_PIPELINE;
	rtpsoDesc.NumSubobjects = static_cast<UINT>(subobjects.size());
	rtpsoDesc.pSubobjects = subobjects.data();

	const HRESULT hr = device->CreateStateObject(&rtpsoDesc, IID_PPV_ARGS(&rtStateObject));
	assert(SUCCEEDED(hr));
}

ComPtr<IDxcBlob> Renderer::compileShader(const std::wstring& fileName, const std::wstring& entryPoint, const std::wstring& target)
{
	if (dxcCreateInstance == nullptr)
	{
		HMODULE dxcModule = LoadLibraryW((getExeDirectory() + L"dxcompiler.dll").c_str());
		assert(dxcModule != nullptr);
		dxcCreateInstance = reinterpret_cast<DxcCreateInstanceProc>(GetProcAddress(dxcModule, "DxcCreateInstance"));
		assert(dxcCreateInstance != nullptr);
	}

	ComPtr<IDxcLibrary> library;
	ComPtr<IDxcCompiler> compiler;
	ComPtr<IDxcBlobEncoding> sourceBlob;

	HRESULT hr = dxcCreateInstance(CLSID_DxcLibrary, IID_PPV_ARGS(&library));
	assert(SUCCEEDED(hr));
	hr = dxcCreateInstance(CLSID_DxcCompiler, IID_PPV_ARGS(&compiler));
	assert(SUCCEEDED(hr));

	const std::wstring filePath = getExeDirectory() + fileName;
	hr = library->CreateBlobFromFile(filePath.c_str(), nullptr, &sourceBlob);
	assert(SUCCEEDED(hr));

	LPCWSTR args[] = { L"-Zi", L"-Qembed_debug", L"-Od", L"-Zpr" };

	ComPtr<IDxcOperationResult> result;
	hr = compiler->Compile(sourceBlob.Get(),
		fileName.c_str(),
		entryPoint.c_str(),
		target.c_str(),
		args, _countof(args),
		nullptr, 0, nullptr,
		&result);
	assert(SUCCEEDED(hr));

	HRESULT status;
	hr = result->GetStatus(&status);
	assert(SUCCEEDED(hr));
	if (FAILED(status))
	{
		ComPtr<IDxcBlobEncoding> errors;
		result->GetErrorBuffer(&errors);
		if (errors)
		{
			OutputDebugStringA(static_cast<const char*>(errors->GetBufferPointer()));
		}
	}
	assert(SUCCEEDED(status));

	ComPtr<IDxcBlob> shaderBlob;
	hr = result->GetResult(&shaderBlob);
	assert(SUCCEEDED(hr));
	return shaderBlob;
}

D3D12_STATE_SUBOBJECT Renderer::createRayGenLibSubObject()
{
	rayGenBlob = compileShader(L"shaders\\ray_tracing_shaders.hlsl", L"rayGen", L"lib_6_5");

	rayGenExportDesc = D3D12_EXPORT_DESC{};
	rayGenExportDesc.Name = L"rayGen";
	rayGenExportDesc.Flags = D3D12_EXPORT_FLAG_NONE;

	rayGenLib.DXILLibrary.pShaderBytecode = rayGenBlob->GetBufferPointer();
	rayGenLib.DXILLibrary.BytecodeLength = rayGenBlob->GetBufferSize();
	rayGenLib.NumExports = 1;
	rayGenLib.pExports = &rayGenExportDesc;

	D3D12_STATE_SUBOBJECT rayGenLibSubobject = {};
	rayGenLibSubobject.Type = D3D12_STATE_SUBOBJECT_TYPE_DXIL_LIBRARY;
	rayGenLibSubobject.pDesc = &rayGenLib;

	return rayGenLibSubobject;
}

D3D12_STATE_SUBOBJECT Renderer::createMissLibSubObject()
{
	missBlob = compileShader(L"shaders\\ray_tracing_shaders.hlsl", L"miss", L"lib_6_5");

	missExportDesc = D3D12_EXPORT_DESC{};
	missExportDesc.Name = L"miss";
	missExportDesc.Flags = D3D12_EXPORT_FLAG_NONE;

	missLib.DXILLibrary.pShaderBytecode = missBlob->GetBufferPointer();
	missLib.DXILLibrary.BytecodeLength = missBlob->GetBufferSize();
	missLib.NumExports = 1;
	missLib.pExports = &missExportDesc;

	D3D12_STATE_SUBOBJECT missLibSubobject = {};
	missLibSubobject.Type = D3D12_STATE_SUBOBJECT_TYPE_DXIL_LIBRARY;
	missLibSubobject.pDesc = &missLib;

	return missLibSubobject;
}

D3D12_STATE_SUBOBJECT Renderer::createShaderConfigSubObject()
{
	shaderConfig = D3D12_RAYTRACING_SHADER_CONFIG{};
	shaderConfig.MaxPayloadSizeInBytes = 4 * 4;
	shaderConfig.MaxAttributeSizeInBytes = 2 * 4;

	D3D12_STATE_SUBOBJECT shaderConfigSubobject = {};
	shaderConfigSubobject.Type = D3D12_STATE_SUBOBJECT_TYPE_RAYTRACING_SHADER_CONFIG;
	shaderConfigSubobject.pDesc = &shaderConfig;

	return shaderConfigSubobject;
}

D3D12_STATE_SUBOBJECT Renderer::createPipelineConfigSubObject()
{
	pipelineConfig = D3D12_RAYTRACING_PIPELINE_CONFIG{};
	pipelineConfig.MaxTraceRecursionDepth = 1;

	D3D12_STATE_SUBOBJECT pipelineConfigSubobject = {};
	pipelineConfigSubobject.Type = D3D12_STATE_SUBOBJECT_TYPE_RAYTRACING_PIPELINE_CONFIG;
	pipelineConfigSubobject.pDesc = &pipelineConfig;

	return pipelineConfigSubobject;
}

D3D12_STATE_SUBOBJECT Renderer::createGlobalRootSignatureSubObject()
{
	globalRootSigDesc = D3D12_GLOBAL_ROOT_SIGNATURE{globalRootSignature.Get()};

	D3D12_STATE_SUBOBJECT rootSigSubobject = {};
	rootSigSubobject.Type = D3D12_STATE_SUBOBJECT_TYPE_GLOBAL_ROOT_SIGNATURE;
	rootSigSubobject.pDesc = &globalRootSigDesc;

	return rootSigSubobject;
}

void Renderer::createRayTracingShaderTexture()
{
	D3D12_RESOURCE_DESC texDesc = {};
	texDesc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
	texDesc.Width = width;
	texDesc.Height = height;
	texDesc.DepthOrArraySize = 1;
	texDesc.MipLevels = 1;
	texDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	texDesc.SampleDesc.Count = 1;
	texDesc.Layout = D3D12_TEXTURE_LAYOUT_UNKNOWN;
	texDesc.Flags = D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;

	D3D12_HEAP_PROPERTIES heapProps = {};
	heapProps.Type = D3D12_HEAP_TYPE_DEFAULT;

	HRESULT hr = device->CreateCommittedResource(&heapProps,
		D3D12_HEAP_FLAG_NONE,
		&texDesc,
		D3D12_RESOURCE_STATE_COPY_SOURCE,
		nullptr,
		IID_PPV_ARGS(&raytracingOutput));
	assert(SUCCEEDED(hr));

	D3D12_DESCRIPTOR_HEAP_DESC heapDesc = {};
	heapDesc.NumDescriptors = 2;
	heapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
	heapDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;

	hr = device->CreateDescriptorHeap(&heapDesc, IID_PPV_ARGS(&uavHeap));
	assert(SUCCEEDED(hr));

	D3D12_UNORDERED_ACCESS_VIEW_DESC uavDesc = {};
	uavDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	uavDesc.ViewDimension = D3D12_UAV_DIMENSION_TEXTURE2D;

	D3D12_CPU_DESCRIPTOR_HANDLE uavHandle = uavHeap->GetCPUDescriptorHandleForHeapStart();
	uavHandle.ptr += device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
	device->CreateUnorderedAccessView(raytracingOutput.Get(), nullptr, &uavDesc, uavHandle);
}

static UINT alignedSize(const UINT size, const UINT alignment)
{
	return (size + alignment - 1) & ~(alignment - 1);
}

void Renderer::createShaderBindingTable()
{
	ComPtr<ID3D12StateObjectProperties> rtStateObjectProps;
	const HRESULT hr = rtStateObject.As(&rtStateObjectProps);
	assert(SUCCEEDED(hr));

	void* rayGenID = rtStateObjectProps->GetShaderIdentifier(L"rayGen");
	void* missID = rtStateObjectProps->GetShaderIdentifier(L"miss");
	void* hitGroupID = rtStateObjectProps->GetShaderIdentifier(L"HitGroup");
	assert(rayGenID != nullptr && missID != nullptr && hitGroupID != nullptr);

	const UINT shaderIDSize = D3D12_SHADER_IDENTIFIER_SIZE_IN_BYTES;
	const UINT recordSize = alignedSize(shaderIDSize, D3D12_RAYTRACING_SHADER_RECORD_BYTE_ALIGNMENT);

	const UINT rayGenOffset = 0;
	const UINT missOffset = alignedSize(rayGenOffset + recordSize, D3D12_RAYTRACING_SHADER_TABLE_BYTE_ALIGNMENT);
	const UINT hitGroupOffset = alignedSize(missOffset + recordSize, D3D12_RAYTRACING_SHADER_TABLE_BYTE_ALIGNMENT);

	const UINT sbtSize = hitGroupOffset + recordSize;

	createSBTUploadHeap(sbtSize);
	createSBTDefaultHeap(sbtSize);
	copySBTDataToUploadHeap(rayGenOffset, missOffset, hitGroupOffset, rayGenID, missID, hitGroupID);
	copySBTDataToDefaultHeap();
	prepareDispatchRaysDesc(recordSize, rayGenOffset, missOffset, hitGroupOffset);
}

void Renderer::copySBTDataToUploadHeap(const UINT rayGenOffset, const UINT missOffset, const UINT hitGroupOffset,
	const void* rayGenID, const void* missID, const void* hitGroupID)
{
	uint8_t* pData = nullptr;
	const HRESULT hr = sbtUploadBuff->Map(0, nullptr, reinterpret_cast<void**>(&pData));
	assert(SUCCEEDED(hr));

	memcpy(pData + rayGenOffset, rayGenID, D3D12_SHADER_IDENTIFIER_SIZE_IN_BYTES);
	memcpy(pData + missOffset, missID, D3D12_SHADER_IDENTIFIER_SIZE_IN_BYTES);
	memcpy(pData + hitGroupOffset, hitGroupID, D3D12_SHADER_IDENTIFIER_SIZE_IN_BYTES);

	sbtUploadBuff->Unmap(0, nullptr);
}

void Renderer::prepareDispatchRaysDesc(const UINT recordSize, const UINT rayGenOffset, const UINT missOffset, const UINT hitGroupOffset)
{
	raysDesc.RayGenerationShaderRecord.StartAddress = sbtDefaultBuff->GetGPUVirtualAddress() + rayGenOffset;
	raysDesc.RayGenerationShaderRecord.SizeInBytes = recordSize;

	raysDesc.MissShaderTable.StartAddress = sbtDefaultBuff->GetGPUVirtualAddress() + missOffset;
	raysDesc.MissShaderTable.SizeInBytes = recordSize;
	raysDesc.MissShaderTable.StrideInBytes = recordSize;

	raysDesc.HitGroupTable.StartAddress = sbtDefaultBuff->GetGPUVirtualAddress() + hitGroupOffset;
	raysDesc.HitGroupTable.SizeInBytes = recordSize;
	raysDesc.HitGroupTable.StrideInBytes = recordSize;

	raysDesc.Width = width;
	raysDesc.Height = height;
	raysDesc.Depth = 1;
	raysDesc.CallableShaderTable = {};
}

void Renderer::createSBTUploadHeap(const UINT sbtSize)
{
	D3D12_HEAP_PROPERTIES heapProps = CD3DX12_HEAP_PROPERTIES(D3D12_HEAP_TYPE_UPLOAD);
	D3D12_RESOURCE_DESC sbtDesc = CD3DX12_RESOURCE_DESC::Buffer(sbtSize);

	const HRESULT hr = device->CreateCommittedResource(&heapProps,
		D3D12_HEAP_FLAG_NONE,
		&sbtDesc,
		D3D12_RESOURCE_STATE_GENERIC_READ,
		nullptr,
		IID_PPV_ARGS(&sbtUploadBuff));
	assert(SUCCEEDED(hr));
}

void Renderer::createSBTDefaultHeap(const UINT sbtSize)
{
	D3D12_HEAP_PROPERTIES heapProps = CD3DX12_HEAP_PROPERTIES(D3D12_HEAP_TYPE_DEFAULT);
	D3D12_RESOURCE_DESC sbtDesc = CD3DX12_RESOURCE_DESC::Buffer(sbtSize);

	const HRESULT hr = device->CreateCommittedResource(&heapProps,
		D3D12_HEAP_FLAG_NONE,
		&sbtDesc,
		D3D12_RESOURCE_STATE_COPY_DEST,
		nullptr,
		IID_PPV_ARGS(&sbtDefaultBuff));
	assert(SUCCEEDED(hr));
}

void Renderer::copySBTDataToDefaultHeap()
{
	HRESULT hr = commandAllocator->Reset();
	assert(SUCCEEDED(hr));
	hr = commandList->Reset(commandAllocator.Get(), nullptr);
	assert(SUCCEEDED(hr));

	commandList->CopyResource(sbtDefaultBuff.Get(), sbtUploadBuff.Get());

	D3D12_RESOURCE_BARRIER barrier = {};
	barrier.Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_DEST;
	barrier.Transition.StateAfter = D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;
	barrier.Transition.pResource = sbtDefaultBuff.Get();
	commandList->ResourceBarrier(1, &barrier);

	hr = commandList->Close();
	assert(SUCCEEDED(hr));

	ID3D12CommandList* ppCommandLists[] = { commandList.Get() };
	commandQueue->ExecuteCommandLists(_countof(ppCommandLists), ppCommandLists);

	waitForGPU();
}

void Renderer::createDevice()
{
	const std::wstring warpPath = getExeDirectory() + L"WARP\\d3d10warp.dll";
	if (LoadLibraryW(warpPath.c_str()) == nullptr)
	{
		OutputDebugStringW((L"Could not load " + warpPath + L"\n").c_str());
	}

	HRESULT hr = CreateDXGIFactory1(IID_PPV_ARGS(&factory));
	assert(SUCCEEDED(hr));

	for (UINT adapterIndx = 0; SUCCEEDED(factory->EnumAdapters1(adapterIndx, &adapter)); adapterIndx++)
	{
		DXGI_ADAPTER_DESC1 desc;
		adapter->GetDesc1(&desc);

		if (desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE)
		{
			continue;
		}

		hr = D3D12CreateDevice(adapter.Get(), D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&device));
		if (FAILED(hr))
		{
			OutputDebugStringW((L"Device creation failed on: " + std::wstring(desc.Description) + L"\n").c_str());
			continue;
		}
		const D3D12_RAYTRACING_TIER tier = getRayTracingTier();
		if (tier>=D3D12_RAYTRACING_TIER_1_0)
		{
			adapterName = desc.Description;
			OutputDebugStringW((L"Using adapter: " + adapterName + L" , raytracing tier " + std::to_wstring(tier) + L"\n").c_str());
			return;
		}
		OutputDebugStringW((L"Skipping adapter without raytracing: " + std::wstring(desc.Description) + L"\n").c_str());
		device.Reset();
	}

	hr = factory->EnumWarpAdapter(IID_PPV_ARGS(&adapter));
	assert(SUCCEEDED(hr));

	hr = D3D12CreateDevice(adapter.Get(), D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&device));
	if (FAILED(hr))
	{
		wchar_t hrText[64];
		swprintf_s(hrText, L"WARP device creation failed, HRESULT 0x%08X\n", static_cast<unsigned int>(hr));
		OutputDebugStringW(hrText);
	}
	assert(SUCCEEDED(hr));

	const D3D12_RAYTRACING_TIER tier = getRayTracingTier();
	assert(tier >= D3D12_RAYTRACING_TIER_1_0);

	DXGI_ADAPTER_DESC1 desc;
	adapter->GetDesc1(&desc);
	adapterName = std::wstring(desc.Description) + L" (WARP)";
	OutputDebugStringW((L"Using adapter: " + adapterName + L", raytracing tier " + std::to_wstring(tier) + L"\n").c_str());
}

void Renderer::createCommandsManagers()
{
	D3D12_COMMAND_QUEUE_DESC queueDesc = {};
	queueDesc.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
	queueDesc.Flags = D3D12_COMMAND_QUEUE_FLAG_NONE;

	HRESULT hr = device->CreateCommandQueue(&queueDesc, IID_PPV_ARGS(&commandQueue));
	assert(SUCCEEDED(hr));

	hr = device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&commandAllocator));
	assert(SUCCEEDED(hr));

	hr = device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, commandAllocator.Get(), nullptr, IID_PPV_ARGS(&commandList));
	assert(SUCCEEDED(hr));

	hr = commandList->Close();
	assert(SUCCEEDED(hr));
}

void Renderer::createSwapChain(HWND windowHandle)
{
	DXGI_SWAP_CHAIN_DESC1 swapChainDesc = {};
	swapChainDesc.Width = width;
	swapChainDesc.Height = height;
	swapChainDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	swapChainDesc.BufferCount = swapChainBuffersCount;
	swapChainDesc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
	swapChainDesc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
	swapChainDesc.SampleDesc.Count = 1;

	ComPtr<IDXGISwapChain1> swapChain1;
	HRESULT hr = factory->CreateSwapChainForHwnd(commandQueue.Get(), windowHandle, &swapChainDesc, nullptr, nullptr, &swapChain1);

	assert(SUCCEEDED(hr));

	hr = swapChain1->QueryInterface(IID_PPV_ARGS(&swapChain));
	assert(SUCCEEDED(hr));
}

void Renderer::createDescriptorHeapForSwapChain()
{
	D3D12_DESCRIPTOR_HEAP_DESC rtvHeapDesc = {};
	rtvHeapDesc.NumDescriptors = swapChainBuffersCount;
	rtvHeapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
	rtvHeapDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_NONE;

	assert(SUCCEEDED(device->CreateDescriptorHeap(&rtvHeapDesc, IID_PPV_ARGS(&rtvHeap))));

	rtvDescriptorSize = device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
}

void Renderer::createRenderTargetViewFromSwapChain()
{
	for (UINT scBuffIndx = 0; scBuffIndx < 2; scBuffIndx++)
	{
		const HRESULT hr = swapChain->GetBuffer(scBuffIndx, IID_PPV_ARGS(&renderTargets[scBuffIndx]));
		assert(SUCCEEDED(hr));

		rtvHandles[scBuffIndx] = rtvHeap->GetCPUDescriptorHandleForHeapStart();
		rtvHandles[scBuffIndx].ptr += scBuffIndx * rtvDescriptorSize;
		device->CreateRenderTargetView(renderTargets[scBuffIndx].Get(), nullptr, rtvHandles[scBuffIndx]);
	}
}

void Renderer::createFence()
{
	const HRESULT hr = device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&fence));
	assert(SUCCEEDED(hr));

	fenceEvent.Attach(CreateEvent(nullptr, FALSE, FALSE,nullptr));
	assert(fenceEvent.IsValid());
}

void Renderer::createVertexBuffer()
{
	Vertex triangleVertices[verticesCount] =
	{
		{  0.0f,  0.5f },
		{  0.5f, -0.5f },
		{ -0.5f, -0.5f }
	};
	const UINT vertexBufferSize = static_cast<UINT>(sizeof(triangleVertices));

	D3D12_HEAP_PROPERTIES uploadHeapProps = CD3DX12_HEAP_PROPERTIES(D3D12_HEAP_TYPE_UPLOAD);
	D3D12_HEAP_PROPERTIES defaultHeapProps = CD3DX12_HEAP_PROPERTIES(D3D12_HEAP_TYPE_DEFAULT);
	D3D12_RESOURCE_DESC bufferDesc = CD3DX12_RESOURCE_DESC::Buffer(vertexBufferSize);

	HRESULT hr = device->CreateCommittedResource(&uploadHeapProps,
		D3D12_HEAP_FLAG_NONE,
		&bufferDesc,
		D3D12_RESOURCE_STATE_GENERIC_READ,
		nullptr,
		IID_PPV_ARGS(&uploadVertexBuffer));
	assert(SUCCEEDED(hr));

	hr = device->CreateCommittedResource(&defaultHeapProps,
		D3D12_HEAP_FLAG_NONE,
		&bufferDesc,
		D3D12_RESOURCE_STATE_COPY_DEST,
		nullptr,
		IID_PPV_ARGS(&vertexBuffer));
	assert(SUCCEEDED(hr));

	void* pVertexData = nullptr;
	hr = uploadVertexBuffer->Map(0, nullptr, &pVertexData);
	assert(SUCCEEDED(hr));
	memcpy(pVertexData, triangleVertices, vertexBufferSize);
	uploadVertexBuffer->Unmap(0, nullptr);

	vertexBufferView = D3D12_VERTEX_BUFFER_VIEW();
	vertexBufferView.BufferLocation = vertexBuffer->GetGPUVirtualAddress();
	vertexBufferView.StrideInBytes = sizeof(Vertex);
	vertexBufferView.SizeInBytes = vertexBufferSize;

	hr = commandAllocator->Reset();
	assert(SUCCEEDED(hr));

	hr = commandList->Reset(commandAllocator.Get(), nullptr);
	assert(SUCCEEDED(hr));

	commandList->CopyBufferRegion(vertexBuffer.Get(), 0, uploadVertexBuffer.Get(), 0, vertexBufferSize);

	D3D12_RESOURCE_BARRIER barrier{};
	barrier.Transition.pResource = vertexBuffer.Get();
	barrier.Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_DEST;
	barrier.Transition.StateAfter = D3D12_RESOURCE_STATE_VERTEX_AND_CONSTANT_BUFFER;
	commandList->ResourceBarrier(1, &barrier);

	hr = commandList->Close();
	assert(SUCCEEDED(hr));

	ID3D12CommandList* ppCommandLists[] = { commandList.Get() };
	commandQueue->ExecuteCommandLists(_countof(ppCommandLists), ppCommandLists);

	waitForGPU();
}

void Renderer::createRootSignature()
{
	CD3DX12_ROOT_PARAMETER1 rootParam;
	rootParam.InitAsConstants(3, 0, 0, D3D12_SHADER_VISIBILITY_ALL);

	CD3DX12_VERSIONED_ROOT_SIGNATURE_DESC rootSignatureDesc;
	rootSignatureDesc.Init_1_1(1, &rootParam, 0, nullptr,
		D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT);

	ComPtr<ID3DBlob> signature;
	ComPtr<ID3DBlob> error;
	HRESULT hr = D3DX12SerializeVersionedRootSignature(&rootSignatureDesc,
		D3D_ROOT_SIGNATURE_VERSION_1_1,
		&signature,
		&error);
	assert(SUCCEEDED(hr));

	hr = device->CreateRootSignature(0,
		signature->GetBufferPointer(),
		signature->GetBufferSize(),
		IID_PPV_ARGS(&rootSignature));
	assert(SUCCEEDED(hr));
}

void Renderer::createPipelineState()
{
	D3D12_GRAPHICS_PIPELINE_STATE_DESC psoDesc = {};

	D3D12_INPUT_ELEMENT_DESC inputLayout[] =
	{
		{ "POSITION", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 }
	};

	psoDesc.pRootSignature = rootSignature.Get();
	psoDesc.PS = {g_const_color, _countof(g_const_color)};
	psoDesc.VS = {g_const_color_vs, _countof(g_const_color_vs)};
	psoDesc.InputLayout = {inputLayout, _countof(inputLayout)};
	psoDesc.RasterizerState = CD3DX12_RASTERIZER_DESC(D3D12_DEFAULT);
	psoDesc.BlendState = CD3DX12_BLEND_DESC(D3D12_DEFAULT);
	psoDesc.DepthStencilState.DepthEnable = FALSE;
	psoDesc.DepthStencilState.StencilEnable = FALSE;
	psoDesc.SampleMask = UINT_MAX;
	psoDesc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
	psoDesc.NumRenderTargets = 1;
	psoDesc.RTVFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM;
	psoDesc.SampleDesc.Count = 1;
	psoDesc.SampleDesc.Quality = 0;

	const HRESULT hr = device->CreateGraphicsPipelineState(&psoDesc, IID_PPV_ARGS(&pipelineState));
	assert(SUCCEEDED(hr));
}

void Renderer::createViewport()
{
	viewport.TopLeftX = 0.0f;
	viewport.TopLeftY = 0.0f;
	viewport.Width = static_cast<float>(width);
	viewport.Height = static_cast<float>(height);
	viewport.MinDepth = 0.0f;
	viewport.MaxDepth = 1.0f;

	scissorRect.left = 0;
	scissorRect.top = 0;
	scissorRect.right = static_cast<LONG>(width);
	scissorRect.bottom = static_cast<LONG>(height);
}

void Renderer::frameBegin()
{
	HRESULT hr = commandAllocator->Reset();
	assert(SUCCEEDED(hr));

	hr = commandList->Reset(commandAllocator.Get(), nullptr);
	assert(SUCCEEDED(hr));
}

void Renderer::renderRasterizedFrame(const FrameData& frameData)
{
	D3D12_RESOURCE_BARRIER barrier{};
	barrier.Transition.pResource = renderTargets[backBufferIdx].Get();
	barrier.Transition.StateBefore = D3D12_RESOURCE_STATE_PRESENT;
	barrier.Transition.StateAfter = D3D12_RESOURCE_STATE_RENDER_TARGET;
	commandList->ResourceBarrier(1, &barrier);

	commandList->OMSetRenderTargets(1, &rtvHandles[backBufferIdx], FALSE, nullptr);
	commandList->ClearRenderTargetView(rtvHandles[backBufferIdx], greenColor, 0, nullptr);

	commandList->SetPipelineState(pipelineState.Get());
	commandList->SetGraphicsRootSignature(rootSignature.Get());

	commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	commandList->IASetVertexBuffers(0, 1, &vertexBufferView);

	commandList->RSSetViewports(1, &viewport);
	commandList->RSSetScissorRects(1, &scissorRect);

	commandList->SetGraphicsRoot32BitConstant(0, static_cast<UINT>(frameIndex), 0);
	commandList->SetGraphicsRoot32BitConstant(0, *reinterpret_cast<const UINT*>(&frameData.offsetX), 1);
	commandList->SetGraphicsRoot32BitConstant(0, *reinterpret_cast<const UINT*>(&frameData.offsetY), 2);

	commandList->DrawInstanced(verticesCount, 1, 0, 0);

	barrier.Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
	barrier.Transition.StateAfter = D3D12_RESOURCE_STATE_PRESENT;
	commandList->ResourceBarrier(1, &barrier);
}

void Renderer::renderRayTracedFrame()
{
	D3D12_RESOURCE_BARRIER barrier{};
	barrier.Transition.pResource = renderTargets[backBufferIdx].Get();
	barrier.Transition.StateBefore = D3D12_RESOURCE_STATE_PRESENT;
	barrier.Transition.StateAfter = D3D12_RESOURCE_STATE_COPY_DEST;
	commandList->ResourceBarrier(1, &barrier);

	barrier = {};
	barrier.Transition.pResource = raytracingOutput.Get();
	barrier.Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_SOURCE;
	barrier.Transition.StateAfter = D3D12_RESOURCE_STATE_UNORDERED_ACCESS;
	commandList->ResourceBarrier(1, &barrier);

	ID3D12DescriptorHeap* heaps[] = { uavHeap.Get() };
	commandList->SetDescriptorHeaps(_countof(heaps), heaps);

	commandList->SetComputeRootSignature(globalRootSignature.Get());
	commandList->SetComputeRootDescriptorTable(0, uavHeap->GetGPUDescriptorHandleForHeapStart());

	commandList->SetPipelineState1(rtStateObject.Get());
	commandList->DispatchRays(&raysDesc);

	barrier = {};
	barrier.Transition.pResource = raytracingOutput.Get();
	barrier.Transition.StateBefore = D3D12_RESOURCE_STATE_UNORDERED_ACCESS;
	barrier.Transition.StateAfter = D3D12_RESOURCE_STATE_COPY_SOURCE;
	commandList->ResourceBarrier(1, &barrier);

	commandList->CopyResource(renderTargets[backBufferIdx].Get(), raytracingOutput.Get());

	barrier = {};
	barrier.Transition.pResource = renderTargets[backBufferIdx].Get();
	barrier.Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_DEST;
	barrier.Transition.StateAfter = D3D12_RESOURCE_STATE_PRESENT;
	commandList->ResourceBarrier(1, &barrier);
}

void Renderer::renderFrameWithSwapChain(const FrameData& frameData)
{
	frameBegin();

	if (useRayTracing)
	{
		renderRayTracedFrame();
	}
	else
	{
		renderRasterizedFrame(frameData);
	}
	
	frameEnd();
}

void Renderer::toggleRenderMode()
{
	useRayTracing = !useRayTracing;
}

bool Renderer::isRayTracing() const
{
	return useRayTracing;
}

void Renderer::waitForGPU()
{
	const HRESULT hr = commandQueue->Signal(fence.Get(), fenceValue);
	assert(SUCCEEDED(hr));

	if (fence->GetCompletedValue() < fenceValue)
	{
		HRESULT waitHr = fence->SetEventOnCompletion(fenceValue, fenceEvent.Get());
		assert(SUCCEEDED(waitHr));

		WaitForSingleObject(fenceEvent.Get(), INFINITE);
	}
	++fenceValue;
}

void Renderer::frameEnd()
{
	HRESULT hr = commandList->Close();
	assert(SUCCEEDED(hr));

	ID3D12CommandList* ppCommandLists[] = { commandList.Get() };
	commandQueue->ExecuteCommandLists(_countof(ppCommandLists), ppCommandLists);

	hr = swapChain->Present(0, 0);
	assert(SUCCEEDED(hr));

	waitForGPU();

	++frameIndex;
	backBufferIdx = swapChain->GetCurrentBackBufferIndex();
}

void Renderer::enableDebugLayer()
{
#ifdef _DEBUG
	ComPtr<ID3D12Debug> debugController;
	if (SUCCEEDED(D3D12GetDebugInterface(IID_PPV_ARGS(&debugController))))
	{
		debugController->EnableDebugLayer();
	}
	else
	{
		std::wcout << L"D3D12 debug layer is not available\n";
	}
#endif
}

D3D12_RAYTRACING_TIER Renderer::getRayTracingTier() const
{
	D3D12_FEATURE_DATA_D3D12_OPTIONS5 options5 = {};
	const HRESULT hr = device->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS5, &options5,sizeof(options5));
	if (FAILED(hr))
	{
		return D3D12_RAYTRACING_TIER_NOT_SUPPORTED;
	}
	return options5.RaytracingTier;
}

void Renderer::stopRendering()
{
	waitForGPU();
}

UINT Renderer::getWidth() const 
{ 
	return width; 
}

UINT Renderer::getHeight() const 
{ 
	return height; 
}

UINT64 Renderer::getFrameIdx() const 
{ 
	return frameIndex; 
}

const std::wstring& Renderer::getAdapterName() const
{
	return adapterName;
}

ComPtr<ID3D12Resource> Renderer::createBuffer(const UINT64 size, const D3D12_HEAP_TYPE heapType, const D3D12_RESOURCE_FLAGS flags, const D3D12_RESOURCE_STATES initialState)
{
	D3D12_HEAP_PROPERTIES heapProps = CD3DX12_HEAP_PROPERTIES(heapType);
	D3D12_RESOURCE_DESC bufferDesc = CD3DX12_RESOURCE_DESC::Buffer(size, flags);

	ComPtr<ID3D12Resource> buffer;
	const HRESULT hr = device->CreateCommittedResource(&heapProps,
		D3D12_HEAP_FLAG_NONE,
		&bufferDesc,
		initialState,
		nullptr,
		IID_PPV_ARGS(&buffer));
	assert(SUCCEEDED(hr));
	return buffer;
}

std::vector<RTVertex> Renderer::createStarVertices() const
{
	const float pi = 3.14159265f;
	const float outerRadius = 2.5f;
	const float innerRadius = 1.0f;
	const float depth = -3.f;

	std::vector<RTVertex> vertices;
	for (int i = 0; i < 10; ++i)
	{
		const float angle0 = pi / 2.f + i * pi / 5.f;
		const float angle1 = pi / 2.f + (i + 1) * pi / 5.f;
		const float radius0 = (i % 2 == 0) ? outerRadius : innerRadius;
		const float radius1 = ((i + 1) % 2 == 0) ? outerRadius : innerRadius;

		vertices.push_back({ 0.f, 0.f, depth });
		vertices.push_back({ radius0 * cosf(angle0), radius0 * sinf(angle0), depth });
		vertices.push_back({ radius1 * cosf(angle1), radius1 * sinf(angle1), depth });
	}
	return vertices;
}

void Renderer::createRTVertexBuffer()
{
	std::vector<RTVertex> sceneVertices = loadCrtsceneVertices(getExeDirectory() + L"scenes\\scene.crtscene");
	if (sceneVertices.empty())
	{
		sceneVertices = createStarVertices();
	}
	rtVerticesCount = static_cast<UINT>(sceneVertices.size());

	const UINT64 bufferSize = rtVerticesCount * sizeof(RTVertex);

	rtUploadVertexBuffer = createBuffer(bufferSize, D3D12_HEAP_TYPE_UPLOAD, D3D12_RESOURCE_FLAG_NONE, D3D12_RESOURCE_STATE_GENERIC_READ);
	rtVertexBuffer = createBuffer(bufferSize, D3D12_HEAP_TYPE_DEFAULT, D3D12_RESOURCE_FLAG_NONE, D3D12_RESOURCE_STATE_COPY_DEST);

	void* pData = nullptr;
	const HRESULT hr = rtUploadVertexBuffer->Map(0, nullptr, &pData);
	assert(SUCCEEDED(hr));
	memcpy(pData, sceneVertices.data(), bufferSize);
	rtUploadVertexBuffer->Unmap(0, nullptr);
}

void Renderer::buildBLAS()
{
	D3D12_RAYTRACING_GEOMETRY_DESC geometryDesc = {};
	geometryDesc.Type = D3D12_RAYTRACING_GEOMETRY_TYPE_TRIANGLES;
	geometryDesc.Flags = D3D12_RAYTRACING_GEOMETRY_FLAG_OPAQUE;
	geometryDesc.Triangles.VertexBuffer.StartAddress = rtVertexBuffer->GetGPUVirtualAddress();
	geometryDesc.Triangles.VertexBuffer.StrideInBytes = sizeof(RTVertex);
	geometryDesc.Triangles.VertexCount = rtVerticesCount;
	geometryDesc.Triangles.VertexFormat = DXGI_FORMAT_R32G32B32_FLOAT;

	D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_INPUTS inputs = {};
	inputs.Type = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL;
	inputs.Flags = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_PREFER_FAST_TRACE;
	inputs.NumDescs = 1;
	inputs.DescsLayout = D3D12_ELEMENTS_LAYOUT_ARRAY;
	inputs.pGeometryDescs = &geometryDesc;

	D3D12_RAYTRACING_ACCELERATION_STRUCTURE_PREBUILD_INFO prebuildInfo = {};
	device->GetRaytracingAccelerationStructurePrebuildInfo(&inputs, &prebuildInfo);

	blasScratch = createBuffer(prebuildInfo.ScratchDataSizeInBytes, D3D12_HEAP_TYPE_DEFAULT,
		D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
	blas = createBuffer(prebuildInfo.ResultDataMaxSizeInBytes, D3D12_HEAP_TYPE_DEFAULT,
		D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_RAYTRACING_ACCELERATION_STRUCTURE);

	D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_DESC buildDesc = {};
	buildDesc.Inputs = inputs;
	buildDesc.ScratchAccelerationStructureData = blasScratch->GetGPUVirtualAddress();
	buildDesc.DestAccelerationStructureData = blas->GetGPUVirtualAddress();

	commandList->BuildRaytracingAccelerationStructure(&buildDesc, 0, nullptr);
}

void Renderer::buildTLAS()
{
	D3D12_RAYTRACING_INSTANCE_DESC instanceDesc = {};
	instanceDesc.Transform[0][0] = 1.f;
	instanceDesc.Transform[1][1] = 1.f;
	instanceDesc.Transform[2][2] = 1.f;
	instanceDesc.InstanceID = 0;
	instanceDesc.InstanceMask = 0xFF;
	instanceDesc.InstanceContributionToHitGroupIndex = 0;
	instanceDesc.Flags = D3D12_RAYTRACING_INSTANCE_FLAG_NONE;
	instanceDesc.AccelerationStructure = blas->GetGPUVirtualAddress();

	instanceDescsBuffer = createBuffer(sizeof(instanceDesc), D3D12_HEAP_TYPE_UPLOAD, D3D12_RESOURCE_FLAG_NONE, D3D12_RESOURCE_STATE_GENERIC_READ);

	void* pData = nullptr;
	HRESULT hr = instanceDescsBuffer->Map(0, nullptr, &pData);
	assert(SUCCEEDED(hr));
	memcpy(pData, &instanceDesc, sizeof(instanceDesc));
	instanceDescsBuffer->Unmap(0, nullptr);

	D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_INPUTS inputs = {};
	inputs.Type = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL;
	inputs.Flags = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_PREFER_FAST_TRACE;
	inputs.NumDescs = 1;
	inputs.DescsLayout = D3D12_ELEMENTS_LAYOUT_ARRAY;
	inputs.InstanceDescs = instanceDescsBuffer->GetGPUVirtualAddress();

	D3D12_RAYTRACING_ACCELERATION_STRUCTURE_PREBUILD_INFO prebuildInfo = {};
	device->GetRaytracingAccelerationStructurePrebuildInfo(&inputs, &prebuildInfo);

	tlasScratch = createBuffer(prebuildInfo.ScratchDataSizeInBytes, D3D12_HEAP_TYPE_DEFAULT,
		D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
	tlas = createBuffer(prebuildInfo.ResultDataMaxSizeInBytes, D3D12_HEAP_TYPE_DEFAULT,
		D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_RAYTRACING_ACCELERATION_STRUCTURE);

	D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_DESC buildDesc = {};
	buildDesc.Inputs = inputs;
	buildDesc.ScratchAccelerationStructureData = tlasScratch->GetGPUVirtualAddress();
	buildDesc.DestAccelerationStructureData = tlas->GetGPUVirtualAddress();

	commandList->BuildRaytracingAccelerationStructure(&buildDesc, 0, nullptr);
}

void Renderer::createAccelerationStructures()
{
	createRTVertexBuffer();

	HRESULT hr = commandAllocator->Reset();
	assert(SUCCEEDED(hr));
	hr = commandList->Reset(commandAllocator.Get(), nullptr);
	assert(SUCCEEDED(hr));

	commandList->CopyBufferRegion(rtVertexBuffer.Get(), 0, rtUploadVertexBuffer.Get(), 0, rtVerticesCount * sizeof(RTVertex));

	D3D12_RESOURCE_BARRIER barrier = {};
	barrier.Transition.pResource = rtVertexBuffer.Get();
	barrier.Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_DEST;
	barrier.Transition.StateAfter = D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;
	commandList->ResourceBarrier(1, &barrier);

	buildBLAS();

	D3D12_RESOURCE_BARRIER uavBarrier = {};
	uavBarrier.Type = D3D12_RESOURCE_BARRIER_TYPE_UAV;
	uavBarrier.Flags = D3D12_RESOURCE_BARRIER_FLAG_NONE;
	uavBarrier.UAV.pResource = blas.Get();
	commandList->ResourceBarrier(1, &uavBarrier);

	buildTLAS();

	hr = commandList->Close();
	assert(SUCCEEDED(hr));

	ID3D12CommandList* ppCommandLists[] = { commandList.Get() };
	commandQueue->ExecuteCommandLists(_countof(ppCommandLists), ppCommandLists);

	waitForGPU();

	createTLASDescriptor();
}

void Renderer::createTLASDescriptor()
{
	D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc = {};
	srvDesc.Format = DXGI_FORMAT_UNKNOWN;
	srvDesc.ViewDimension = D3D12_SRV_DIMENSION_RAYTRACING_ACCELERATION_STRUCTURE;
	srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
	srvDesc.RaytracingAccelerationStructure.Location = tlas->GetGPUVirtualAddress();

	device->CreateShaderResourceView(nullptr, &srvDesc, uavHeap->GetCPUDescriptorHandleForHeapStart());
}

D3D12_STATE_SUBOBJECT Renderer::createClosestHitLibSubObject()
{
	closestHitBlob = compileShader(L"shaders\\ray_tracing_shaders.hlsl", L"closestHit", L"lib_6_5");

	closestHitExportDesc = D3D12_EXPORT_DESC{};
	closestHitExportDesc.Name = L"closestHit";
	closestHitExportDesc.Flags = D3D12_EXPORT_FLAG_NONE;

	closestHitLib = D3D12_DXIL_LIBRARY_DESC{};
	closestHitLib.DXILLibrary.pShaderBytecode = closestHitBlob->GetBufferPointer();
	closestHitLib.DXILLibrary.BytecodeLength = closestHitBlob->GetBufferSize();
	closestHitLib.NumExports = 1;
	closestHitLib.pExports = &closestHitExportDesc;

	D3D12_STATE_SUBOBJECT closestHitLibSubobject = {};
	closestHitLibSubobject.Type = D3D12_STATE_SUBOBJECT_TYPE_DXIL_LIBRARY;
	closestHitLibSubobject.pDesc = &closestHitLib;

	return closestHitLibSubobject;
}

D3D12_STATE_SUBOBJECT Renderer::createHitGroupSubObject()
{
	hitGroupDesc = D3D12_HIT_GROUP_DESC{};
	hitGroupDesc.HitGroupExport = L"HitGroup";
	hitGroupDesc.Type = D3D12_HIT_GROUP_TYPE_TRIANGLES;
	hitGroupDesc.ClosestHitShaderImport = L"closestHit";

	D3D12_STATE_SUBOBJECT hitGroupSubobject = {};
	hitGroupSubobject.Type = D3D12_STATE_SUBOBJECT_TYPE_HIT_GROUP;
	hitGroupSubobject.pDesc = &hitGroupDesc;

	return hitGroupSubobject;
}