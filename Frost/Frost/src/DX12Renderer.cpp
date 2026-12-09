#include "DX12Renderer.h"
#include "../include/directx/d3dx12.h"

namespace Frost {
	
	
	Renderer* Renderer::Create(void* hwnd, Timer* timer)
	{
		return new DX12Renderer(hwnd, timer);
	}

	DX12Renderer::DX12Renderer(void* hwnd, Timer* timer)
	{
		appTimer = timer;
		mhMainWnd = (HWND)hwnd;
		Init();
	}

	void DX12Renderer::Init()
	{
		// std::cout << "INITIALISING RENDERER" << std::endl;

//#if defined(DEBUG) || defined(_DEBUG) 
		// Enable the D3D12 debug layer.
		{
			Microsoft::WRL::ComPtr<ID3D12Debug> debugController;
			D3D12GetDebugInterface(IID_PPV_ARGS(&debugController));
			assert(debugController.Get());
			debugController->EnableDebugLayer();
		}
//#endif

		// Create Factory
		CreateDXGIFactory1(IID_PPV_ARGS(&mdxgiFactory)); // Used to create swap chain
		assert(mdxgiFactory);


		// Create Device
		HRESULT hardwareResult = D3D12CreateDevice(
			nullptr, // Default adaptor
			D3D_FEATURE_LEVEL_11_0,
			IID_PPV_ARGS(&md3dDevice));


		// Fallback to WARP device
		if (FAILED(hardwareResult))
		{
			Microsoft::WRL::ComPtr<IDXGIAdapter> pWarpAdapter;
			mdxgiFactory->EnumWarpAdapter(IID_PPV_ARGS(&pWarpAdapter));

			D3D12CreateDevice(
				pWarpAdapter.Get(),
				D3D_FEATURE_LEVEL_11_0,
				IID_PPV_ARGS(&md3dDevice));
		}

		// Create Fence for synchronisation
		md3dDevice->CreateFence(
			0,
			D3D12_FENCE_FLAG_NONE,
			IID_PPV_ARGS(&mFence));

		// Descriptor Heap sizes (?)
		mRtvDescriptorSize = md3dDevice->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
		mDsvDescriptorSize = md3dDevice->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_DSV);
		mCbvSrvUavDescriptorSize = md3dDevice->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);


		// Multisampling / Anti-aliasing
		msQualityLevels.Format = mBackBufferFormat;
		msQualityLevels.SampleCount = 4;
		msQualityLevels.Flags = D3D12_MULTISAMPLE_QUALITY_LEVELS_FLAG_NONE;
		msQualityLevels.NumQualityLevels = 0;
		md3dDevice->CheckFeatureSupport(
			D3D12_FEATURE_MULTISAMPLE_QUALITY_LEVELS,
			&msQualityLevels,
			sizeof(msQualityLevels));

		m4xMsaaQuality = msQualityLevels.NumQualityLevels;
		assert(m4xMsaaQuality > 0 && "Unexpected MSAA quality level");


		// Create Command Queue and Command List
		CreateCommandObjects();

		// Create Swap Chain
		mClientWidth = 1280;
		mClientHeight = 720;
		CreateSwapChain();

		// Create Descriptor Heaps
		CreateRtvAndDsvDescriptorHeaps();
		
		mCommandList->Reset(mDirectCmdListAlloc.Get(), nullptr);

		CreateRootSignature();

		BuildShadersAndInputLayout();
		BuildShapeGeometry();
		BuildRenderItems();
		BuildFrameResources();
		BuildDescriptorHeaps();
		BuildConstantBufferViews();
		BuildPSOs();

		mCommandList->Close();
		
		ID3D12CommandList* cmdsLists[] = { mCommandList.Get() };
		mCommandQueue->ExecuteCommandLists(_countof(cmdsLists), cmdsLists);

		FlushCommandQueue();

		OnResize(mClientWidth, mClientHeight);
	}

	//void DX12Renderer::UpdateCamera(double time)
	//{
	//	// Build the view matrix.
	//	//XMVECTOR pos	= XMLoadFloat3(&mCam->GetPos());
	//	//
	//	//Vector3 targetPos = mCam->GetPos() + mCam->GetForwardVector();
	//	//XMVECTOR target = XMLoadFloat3(&targetPos);
	//	//
	//	//XMVECTOR up		= XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f);

	//	//XMMATRIX view = XMMatrixLookAtLH(pos, target, up);
	//	mView = mCam->GetViewMatrix();
	//}

	void DX12Renderer::Update(double time)
	{
		//UpdateCamera(time);
		mView = mCam->GetViewMatrix();

		// Cycle through the circular frame resource array.
		mCurrFrameResourceIndex = (mCurrFrameResourceIndex + 1) % gNumFrameResources;
		mCurrFrameResource = mFrameResources[mCurrFrameResourceIndex].get();

		// Has the GPU finished processing the commands of the current frame resource?
		// If not, wait until the GPU has completed commands up to this fence point.
		if (mCurrFrameResource->Fence != 0 && mFence->GetCompletedValue() < mCurrFrameResource->Fence)
		{
			HANDLE eventHandle = CreateEventEx(nullptr, false, false, EVENT_ALL_ACCESS);
			mFence->SetEventOnCompletion(mCurrFrameResource->Fence, eventHandle);
			WaitForSingleObject(eventHandle, INFINITE);
			CloseHandle(eventHandle);
		}

		UpdateObjectCBs(time);
		UpdateMainPassCBs(time);
	}

	void DX12Renderer::Render(double time)
	{
		Update(time);

		auto cmdListAlloc = mCurrFrameResource->CmdListAlloc;

		// Reuse the memory associated with command recording.
		// We can only reset when the associated command lists have finished execution on the GPU.
		cmdListAlloc->Reset();

		// A command list can be reset after it has been added to the command queue via ExecuteCommandList.
		// Reusing the command list reuses memory.

		mCommandList->Reset(cmdListAlloc.Get(), mPSOs["identity"].Get());

		mCommandList->RSSetViewports(1, &mScreenViewport);
		mCommandList->RSSetScissorRects(1, &mScissorRect);

		// Indicate a state transition on the resource usage.
		mCommandList->ResourceBarrier(1, &CD3DX12_RESOURCE_BARRIER::Transition(CurrentBackBuffer(),
			D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_RENDER_TARGET));

		// Clear the back buffer and depth buffer.
		mCommandList->ClearRenderTargetView(CurrentBackBufferView(), Colors::LightSteelBlue, 0, nullptr);
		mCommandList->ClearDepthStencilView(DepthStencilView(), D3D12_CLEAR_FLAG_DEPTH | D3D12_CLEAR_FLAG_STENCIL, 1.0f, 0, 0, nullptr);

		// Specify the buffers we are going to render to.
		mCommandList->OMSetRenderTargets(1, &CurrentBackBufferView(), true, &DepthStencilView());

		ID3D12DescriptorHeap* descriptorHeaps[] = { mCbvHeap.Get() };
		mCommandList->SetDescriptorHeaps(_countof(descriptorHeaps), descriptorHeaps);

		mCommandList->SetGraphicsRootSignature(mRootSignature.Get());

		int passCbvIndex = mPassCbvOffset + mCurrFrameResourceIndex;
		auto passCbvHandle = CD3DX12_GPU_DESCRIPTOR_HANDLE(mCbvHeap->GetGPUDescriptorHandleForHeapStart());
		passCbvHandle.Offset(passCbvIndex, mCbvSrvUavDescriptorSize);
		mCommandList->SetGraphicsRootDescriptorTable(1, passCbvHandle);

		DrawRenderItems(mCommandList.Get(), mOpaqueRItems);

		// Indicate a state transition on the resource usage.
		mCommandList->ResourceBarrier(1, &CD3DX12_RESOURCE_BARRIER::Transition(CurrentBackBuffer(),
			D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PRESENT));

		// Done recording commands.
		mCommandList->Close();

		// Add the command list to the queue for execution.
		ID3D12CommandList* cmdsLists[] = { mCommandList.Get() };
		mCommandQueue->ExecuteCommandLists(_countof(cmdsLists), cmdsLists);

		// Swap the back and front buffers
		mSwapChain->Present(0, 0);
		mCurrBackBuffer = (mCurrBackBuffer + 1) % SwapChainBufferCount;

		// Advance the fence value to mark commands up to this fence point.
		mCurrFrameResource->Fence = ++mCurrentFence;

		// Add an instruction to the command queue to set a new fence point. 
		// Because we are on the GPU timeline, the new fence point won't be 
		// set until the GPU finishes processing all the commands prior to this Signal().
		mCommandQueue->Signal(mFence.Get(), mCurrentFence);

		{
			//// Reuse the memory associated with command recording
			//// We can only reset when the associated command lists have finsihed execution on the GPU
			//mDirectCmdListAlloc->Reset();

			//// A command list can be reset after it has been added to the command queue via ExecuteCommandList
			//// Reusing the command list reuses memory
			//mCommandList->Reset(mDirectCmdListAlloc.Get(), mPSO.Get());

			//// Convert Spherical to Cartesian coordinates.
			//float x = mRadius * sinf(mPhi) * cosf(mTheta);
			//float z = mRadius * sinf(mPhi) * sinf(mTheta);
			//float y = mRadius * cosf(mPhi);

			//// Build the view matrix.
			//XMVECTOR pos = XMVectorSet(x, y, z, 1.0f);
			//XMVECTOR target = XMVectorZero();
			//XMVECTOR up = XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f);

			//XMMATRIX view = XMMatrixLookAtLH(pos, target, up);
			//mView = view;

			//XMMATRIX world = mWorld;
			//XMMATRIX proj = mProj;
			//XMMATRIX worldViewProj = world * view * proj;

			//// Update the constant buffer with the latest worldViewProj matrix.
			//ObjectConstants objConstants;
			//objConstants.World = XMMatrixIdentity();
			//
			//objConstants.WorldViewProj = XMMatrixTranspose(worldViewProj);
			//objConstants.gTime = XMFLOAT4(time, 0, 0, 0);
			//objConstants.pulseColor = XMFLOAT4(Colors::Aquamarine);
			//mObjectCB->CopyData(0, objConstants);
			//
			//mCommandList->RSSetViewports(1, &mScreenViewport);
			//mCommandList->RSSetScissorRects(1, &mScissorRect);

			//// Indicate a state transition on the resource usage
			//mCommandList->ResourceBarrier(1, &CD3DX12_RESOURCE_BARRIER::Transition(CurrentBackBuffer(), D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_RENDER_TARGET));

			//// Clear the back buffer and depth buffer
			//mCommandList->ClearRenderTargetView(CurrentBackBufferView(), Colors::LightSteelBlue, 0, nullptr);
			//mCommandList->ClearDepthStencilView(DepthStencilView(), D3D12_CLEAR_FLAG_DEPTH | D3D12_CLEAR_FLAG_STENCIL, 1.0f, 0, 0, nullptr);

			//// Specify the buffers we are going to render to
			//mCommandList->OMSetRenderTargets(1, &CurrentBackBufferView(), true, &DepthStencilView());

			//ID3D12DescriptorHeap* descriptorHeaps[] = { mCbvHeap.Get() };
			//mCommandList->SetDescriptorHeaps(_countof(descriptorHeaps), descriptorHeaps);

			//mCommandList->SetGraphicsRootSignature(mRootSignature.Get());

			//mCommandList->IASetVertexBuffers(0, 1, &mBoxGeo->VertexBufferView());
			////std::cout << mBoxGeo->VertexBufferView().BufferLocation << std::endl;
			//mCommandList->IASetIndexBuffer(&mBoxGeo->IndexBufferView());
			////std::cout << mBoxGeo->IndexBufferView().BufferLocation << std::endl;
			//mCommandList->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

			//mCommandList->SetGraphicsRootDescriptorTable(0, mCbvHeap->GetGPUDescriptorHandleForHeapStart());

			//mCommandList->DrawIndexedInstanced(mBoxGeo->DrawArgs["box"].IndexCount, 1, 0, 0, 0);

			//// Indicate a state transition on the resource usage
			//mCommandList->ResourceBarrier(1, &CD3DX12_RESOURCE_BARRIER::Transition(CurrentBackBuffer(), D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PRESENT));

			//// Done recording commands
			//mCommandList->Close();

			//// Add the command list tot he queue for execution
			//ID3D12CommandList* cmdsLists[] = { mCommandList.Get() };
			//mCommandQueue->ExecuteCommandLists(_countof(cmdsLists), cmdsLists);

			//// Swap the back and front buffers
			//mSwapChain->Present(0, 0);
			//mCurrBackBuffer = (mCurrBackBuffer + 1) % SwapChainBufferCount;

			//// Wait until frame commands are complete (inefficient, for simplicity)
			//FlushCommandQueue();
			////mBoxGeo->DisposeUploaders();
		}
	}

	void DX12Renderer::OnResize(float width, float height)
	{
		// std::cout << "--- RENDERER ---  : Window Resized" << std::endl;
		
		// Flush before changing any resources
		FlushCommandQueue();

		mCommandList->Reset(mDirectCmdListAlloc.Get(), nullptr);

		mClientWidth = width;
		mClientHeight = height;

		if (mCam != nullptr) { mCam->SetAspectRatio(width / height); };

		// Release the previous resources we will be recreating
		for (int i = 0; i < SwapChainBufferCount; i++)
		{
			mSwapChainBuffer[i].Reset();
		}
		mDepthStencilBuffer.Reset();

		// Resize the swap chain
		mSwapChain->ResizeBuffers(
			SwapChainBufferCount,
			mClientWidth,
			mClientHeight,
			mBackBufferFormat,
			DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH);

		mCurrBackBuffer = 0;

		// Create an RTV for each buffer in swap chain
		CD3DX12_CPU_DESCRIPTOR_HANDLE rtvHeapHandle(mRtvHeap->GetCPUDescriptorHandleForHeapStart());
		for (UINT i = 0; i < SwapChainBufferCount; i++)
		{
			// Get the ith buffer in the swap chain
			mSwapChain->GetBuffer(i, IID_PPV_ARGS(&mSwapChainBuffer[i]));

			// Create an RTV to it
			md3dDevice->CreateRenderTargetView(mSwapChainBuffer[i].Get(), nullptr, rtvHeapHandle);

			// Next entry in heap
			rtvHeapHandle.Offset(1, mRtvDescriptorSize);
		}

		// Create the depth/stencil buffer and view
		D3D12_RESOURCE_DESC depthStencilDesc;
		depthStencilDesc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
		depthStencilDesc.Alignment = 0;
		depthStencilDesc.Width = mClientWidth;
		depthStencilDesc.Height = mClientHeight;
		depthStencilDesc.DepthOrArraySize = 1;
		depthStencilDesc.MipLevels = 1;
		depthStencilDesc.Format = mDepthStencilFormat;
		depthStencilDesc.SampleDesc.Count = m4xMsaaState ? 4 : 1;
		depthStencilDesc.SampleDesc.Quality = m4xMsaaState ? (m4xMsaaQuality - 1) : 0;
		depthStencilDesc.Layout = D3D12_TEXTURE_LAYOUT_UNKNOWN;
		depthStencilDesc.Flags = D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL;
		
		D3D12_CLEAR_VALUE optClear;
		optClear.Format = mDepthStencilFormat;
		optClear.DepthStencil.Depth = 1.0f;
		optClear.DepthStencil.Stencil = 0;

		md3dDevice->CreateCommittedResource(
			&CD3DX12_HEAP_PROPERTIES(D3D12_HEAP_TYPE_DEFAULT),
			D3D12_HEAP_FLAG_NONE,
			&depthStencilDesc,
			D3D12_RESOURCE_STATE_COMMON,
			&optClear,
			IID_PPV_ARGS(mDepthStencilBuffer.GetAddressOf()));

		// Create descriptor to mip level 0 of entire resource using the format of the resource.
		D3D12_DEPTH_STENCIL_VIEW_DESC dsvDesc;
		dsvDesc.Flags = D3D12_DSV_FLAG_NONE;
		dsvDesc.ViewDimension = D3D12_DSV_DIMENSION_TEXTURE2D;
		dsvDesc.Format = mDepthStencilFormat;
		dsvDesc.Texture2D.MipSlice = 0;
		md3dDevice->CreateDepthStencilView(mDepthStencilBuffer.Get(), &dsvDesc, DepthStencilView());

		// Transition the resource from its initial state to be used as a depth buffer.
		mCommandList->ResourceBarrier(1, &CD3DX12_RESOURCE_BARRIER::Transition(mDepthStencilBuffer.Get(),
			D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_DEPTH_WRITE));

		// Execute the resize commands.
		mCommandList->Close();
		ID3D12CommandList* cmdsLists[] = { mCommandList.Get() };
		mCommandQueue->ExecuteCommandLists(_countof(cmdsLists), cmdsLists);

		// Wait until resize is complete.
		FlushCommandQueue();

		// Update the viewport transform to cover the client area.
		mScreenViewport.TopLeftX = 0;
		mScreenViewport.TopLeftY = 0;
		mScreenViewport.Width = static_cast<float>(mClientWidth);
		mScreenViewport.Height = static_cast<float>(mClientHeight);
		mScreenViewport.MinDepth = 0.0f;
		mScreenViewport.MaxDepth = 1.0f;

		mScissorRect = { 0, 0, mClientWidth, mClientHeight };

		XMMATRIX P = XMMatrixPerspectiveFovLH(0.25f * XM_PI, width/height, 1.0f, 1000.0f);
		mProj = P;

		// std::cout << "--- RENDERER ---  : Finished Resizing Window" << std::endl;
	}

	void DX12Renderer::CreateCommandObjects()
	{
		// std::cout << "--- RENDERER ---  : Creating Command Objects" << std::endl;

		D3D12_COMMAND_QUEUE_DESC queueDesc = {};
		queueDesc.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
		queueDesc.Flags = D3D12_COMMAND_QUEUE_FLAG_NONE;
		md3dDevice->CreateCommandQueue(&queueDesc, IID_PPV_ARGS(&mCommandQueue));
		assert(mCommandQueue.Get());
		md3dDevice->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(mDirectCmdListAlloc.GetAddressOf()));
		assert(mDirectCmdListAlloc.Get());
		md3dDevice->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT,
										mDirectCmdListAlloc.Get(),	// Associated command allocator
										nullptr, IID_PPV_ARGS(mCommandList.GetAddressOf()));
		assert(mCommandList.Get());

		// Start off closed because the first time we refer to the 
		// command list we Reset() which requires it being closed first
		mCommandList->Close();
	}

	void DX12Renderer::CreateSwapChain()
	{
		// std::cout << "--- RENDERER ---  : Creating Swap Chain" << std::endl;

		// Reset in case we had already created a swap chain previously
		mSwapChain.Reset();

		// Creating the descriptor for the swap chain
		DXGI_SWAP_CHAIN_DESC swapDesc;
		swapDesc.BufferDesc.Width = mClientWidth;
		swapDesc.BufferDesc.Height = mClientHeight;
		swapDesc.BufferDesc.RefreshRate.Numerator = 60;
		swapDesc.BufferDesc.RefreshRate.Denominator = 1;
		swapDesc.BufferDesc.Format = mBackBufferFormat;
		swapDesc.BufferDesc.ScanlineOrdering = DXGI_MODE_SCANLINE_ORDER_UNSPECIFIED;
		swapDesc.BufferDesc.Scaling = DXGI_MODE_SCALING_UNSPECIFIED;
		swapDesc.SampleDesc.Count = m4xMsaaState ? 4 : 1;
		swapDesc.SampleDesc.Quality = m4xMsaaState ? (m4xMsaaQuality - 1) : 0;
		swapDesc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
		swapDesc.BufferCount = SwapChainBufferCount;
		swapDesc.OutputWindow = mhMainWnd;
		swapDesc.Windowed = true;
		swapDesc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
		swapDesc.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
		

		// Using that descriptor to create the swap chain
		mdxgiFactory->CreateSwapChain(
			mCommandQueue.Get(),
			&swapDesc,
			mSwapChain.GetAddressOf());
		assert(mSwapChain.Get());
	}

	void DX12Renderer::CreateRtvAndDsvDescriptorHeaps()
	{
		// std::cout << "--- RENDERER ---  : Creating RTV and DSV Descriptor Heaps" << std::endl;

		D3D12_DESCRIPTOR_HEAP_DESC rtvHeapDesc;
		rtvHeapDesc.NumDescriptors = SwapChainBufferCount;
		rtvHeapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
		rtvHeapDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_NONE;
		rtvHeapDesc.NodeMask = 0;
		md3dDevice->CreateDescriptorHeap(&rtvHeapDesc, IID_PPV_ARGS(mRtvHeap.GetAddressOf()));
		assert(mRtvHeap.Get());

		D3D12_DESCRIPTOR_HEAP_DESC dsvHeapDesc;
		dsvHeapDesc.NumDescriptors = 1;
		dsvHeapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_DSV;
		dsvHeapDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_NONE;
		dsvHeapDesc.NodeMask = 0;
		md3dDevice->CreateDescriptorHeap(&dsvHeapDesc, IID_PPV_ARGS(mDsvHeap.GetAddressOf()));
		assert(mDsvHeap.Get());
	}

	ID3D12Resource* DX12Renderer::CurrentBackBuffer() const
	{
		return mSwapChainBuffer[mCurrBackBuffer].Get();
	}

	D3D12_CPU_DESCRIPTOR_HANDLE DX12Renderer::CurrentBackBufferView() const
	{
		// std::cout << "--- RENDERER ---  : Getting back buffer view" << std::endl;
		return CD3DX12_CPU_DESCRIPTOR_HANDLE(
			mRtvHeap->GetCPUDescriptorHandleForHeapStart(),
			mCurrBackBuffer,
			mRtvDescriptorSize);
	}

	D3D12_CPU_DESCRIPTOR_HANDLE DX12Renderer::DepthStencilView() const
	{
		return mDsvHeap->GetCPUDescriptorHandleForHeapStart();
	}

	void DX12Renderer::FlushCommandQueue()
	{
		// std::cout << "--- RENDERER ---  : Command Queue Flushed" << std::endl;

		mCurrentFence++;

		// Add instruction to command queue to set a new fence point
		// New fence point won't be set until GPU finishes processing all commands prior to this Signal()
		mCommandQueue->Signal(mFence.Get(), mCurrentFence);

		// Wait until GPU has completed commands up to this fence point
		if (mFence->GetCompletedValue() < mCurrentFence)
		{
			HANDLE eventHandle = CreateEventEx(nullptr, false, false, EVENT_ALL_ACCESS);

			// Fire event when GPU hits current fence
			mFence->SetEventOnCompletion(mCurrentFence, eventHandle);

			// Wait until the GPU hits current fence event is fired
			WaitForSingleObject(eventHandle, INFINITE);
			CloseHandle(eventHandle);
		}
	}

	Microsoft::WRL::ComPtr<ID3D12Resource> DX12Renderer::CreateDefaultBuffer(ID3D12Device* device, ID3D12GraphicsCommandList* cmdList,
																			const void* initData, UINT64 byteSize,
																			Microsoft::WRL::ComPtr<ID3D12Resource>& uploadBuffer)
	{
		Microsoft::WRL::ComPtr<ID3D12Resource> defaultBuffer;

		// Create the actual default buffer resource (read-only from the gpu, for static meshes basically)
		device->CreateCommittedResource(
			&CD3DX12_HEAP_PROPERTIES(D3D12_HEAP_TYPE_DEFAULT),
			D3D12_HEAP_FLAG_NONE,
			&CD3DX12_RESOURCE_DESC::Buffer(byteSize),
			D3D12_RESOURCE_STATE_COMMON,
			nullptr,
			IID_PPV_ARGS(defaultBuffer.GetAddressOf()));
		assert(defaultBuffer.Get());

		// Create intermediate upload heap (CPU can't write to the default buffer directly, has to go through upload heap first)
		device->CreateCommittedResource(
			&CD3DX12_HEAP_PROPERTIES(D3D12_HEAP_TYPE_UPLOAD),
			D3D12_HEAP_FLAG_NONE,
			&CD3DX12_RESOURCE_DESC::Buffer(byteSize),
			D3D12_RESOURCE_STATE_GENERIC_READ,
			nullptr,
			IID_PPV_ARGS(uploadBuffer.GetAddressOf()));
		assert(uploadBuffer.Get());

		// Describe the data we want to copy into the default buffer
		D3D12_SUBRESOURCE_DATA subResourceData = {};
		subResourceData.pData = initData;
		subResourceData.RowPitch = byteSize;
		subResourceData.SlicePitch = subResourceData.RowPitch;

		// Schedule to copy the data from the upload heap to the default buffer
		// The helper function UpdateSubresources will copy the CPU memory into the intermediate upload heap
		// Then, using ID3D12CommandList::CopySubresourceRegion, the intermediate upload heap data will be copied to mBuffer
		cmdList->ResourceBarrier(1,
			&CD3DX12_RESOURCE_BARRIER::Transition(defaultBuffer.Get(),
				D3D12_RESOURCE_STATE_COMMON,
				D3D12_RESOURCE_STATE_COPY_DEST));
		
		UpdateSubresources<1>(cmdList,
			defaultBuffer.Get(), uploadBuffer.Get(),
			0, 0, 1, &subResourceData);

		cmdList->ResourceBarrier(1,
			&CD3DX12_RESOURCE_BARRIER::Transition(defaultBuffer.Get(),
				D3D12_RESOURCE_STATE_COPY_DEST,
				D3D12_RESOURCE_STATE_GENERIC_READ));

		// Note : uploadBuffer has to be kept alive after the above function calls because the command list has not been 
		// executed yet that performs the actual copy 
		// The caller can Release the uploadBuffer after it knows the copy has been executed
		
		// std::cout << "--- RENDERER ---  : Created Upload Buffer" << std::endl;

		return defaultBuffer;
	}

	void DX12Renderer::CreateCbvDescriptorHeaps()
	{
		// Create Descriptor heaps ----------------------------------------------

		D3D12_DESCRIPTOR_HEAP_DESC cbvHeapDesc;
		cbvHeapDesc.NumDescriptors = 1;
		cbvHeapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
		cbvHeapDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
		cbvHeapDesc.NodeMask = 0;

		md3dDevice->CreateDescriptorHeap(&cbvHeapDesc, IID_PPV_ARGS(&mCbvHeap));
		assert(mCbvHeap.Get());
		
		// std::cout << "--- RENDERER ---  : Created Descriptor Heaps" << std::endl;
	}

	void DX12Renderer::CreateConstantBuffers()
	{
		// Create Constant Buffers ----------------------------------------------

		//ObjectConstants objConstants;

		// Constant buffer to store the constants of n object
		mObjectCB = std::make_unique<DX12UploadBuffer<ObjectConstants>>(md3dDevice.Get(), 1, true);

		UINT objectCBByteSize = DX12UploadBuffer<ObjectConstants>::CalcConstantBufferByteSize(sizeof(ObjectConstants));

		// Address to start of the buffer (0th constant buffer)
		D3D12_GPU_VIRTUAL_ADDRESS cbAddress = mObjectCB->Resource()->GetGPUVirtualAddress();

		// Offset to the ith object constant buffer in the buffer
		int boxCBufIndex = 0; // i
		cbAddress += boxCBufIndex * objectCBByteSize;

		// Describes subset of the constant buffer resource to bind to the HLSL constant buffer structure
		D3D12_CONSTANT_BUFFER_VIEW_DESC cbvDesc;
		cbvDesc.BufferLocation = cbAddress;
		cbvDesc.SizeInBytes = objectCBByteSize;

		md3dDevice->CreateConstantBufferView(&cbvDesc, mCbvHeap->GetCPUDescriptorHandleForHeapStart());

		// std::cout << "--- RENDERER ---  : Created CBV" << std::endl;

	}

	void DX12Renderer::CreateRootSignature()
	{

		// Create a descriptor table of CBVs.
		CD3DX12_DESCRIPTOR_RANGE cbvTable0;
		cbvTable0.Init(D3D12_DESCRIPTOR_RANGE_TYPE_CBV, 1, 0);
		
		CD3DX12_DESCRIPTOR_RANGE cbvTable1;
		cbvTable1.Init(D3D12_DESCRIPTOR_RANGE_TYPE_CBV, 1, 1);
		
		CD3DX12_ROOT_PARAMETER slotRootParameter[2];

		slotRootParameter[0].InitAsDescriptorTable(1, &cbvTable0);
		slotRootParameter[1].InitAsDescriptorTable(1, &cbvTable1);

		// A root signature is an array of root parameters.
		CD3DX12_ROOT_SIGNATURE_DESC rootSigDesc(2, slotRootParameter, 0, nullptr,
			D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT);

		// create a root signature with a single slot which points to a descriptor range consisting of a single constant buffer
		Microsoft::WRL::ComPtr<ID3DBlob> serializedRootSig = nullptr;
		Microsoft::WRL::ComPtr<ID3DBlob> errorBlob = nullptr;
		HRESULT hr = D3D12SerializeRootSignature(&rootSigDesc, D3D_ROOT_SIGNATURE_VERSION_1,
			serializedRootSig.GetAddressOf(), errorBlob.GetAddressOf());

		if (errorBlob != nullptr)
		{
			::OutputDebugStringA((char*)errorBlob->GetBufferPointer());
		}

		HRESULT hr2 = md3dDevice->CreateRootSignature(
			0,
			serializedRootSig->GetBufferPointer(),
			serializedRootSig->GetBufferSize(),
			IID_PPV_ARGS(&mRootSignature));
		HRESULT hr3 = md3dDevice->GetDeviceRemovedReason();
		assert(mRootSignature.Get());
	}

	Microsoft::WRL::ComPtr<ID3DBlob> DX12Renderer::CompileShader(const std::wstring& filename, const D3D_SHADER_MACRO* defines, const std::string& entrypoint, const std::string& target)
	{
		UINT compileFlags = 0;

//#if defined(DEBUG) || defined(_DEBUG)
		compileFlags = D3DCOMPILE_DEBUG | D3DCOMPILE_SKIP_OPTIMIZATION;
//#endif

		HRESULT hr = S_OK;

		Microsoft::WRL::ComPtr<ID3DBlob> byteCode = nullptr;
		Microsoft::WRL::ComPtr<ID3DBlob> errors;

		hr = D3DCompileFromFile(filename.c_str(), defines, D3D_COMPILE_STANDARD_FILE_INCLUDE, entrypoint.c_str(), target.c_str(), compileFlags, 0, &byteCode, &errors);

		if (FAILED(hr))
		{
			// std::cout << "Failed to compile shader" << std::endl;
		}

		// Output errors to debug window
		if (errors != nullptr)
			OutputDebugStringA((char*)errors->GetBufferPointer());

		assert(byteCode);

		// std::cout << "--- RENDERER ---  : Finished Compiling Shader code" << std::endl;

		return byteCode;
	}


	void DX12Renderer::DrawStaticCube()
	{

		// GEOMETRY

		mCommandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
		
		std::array<Vertex, 8> vertices = 
		{ 
			Vertex({ XMFLOAT3(-1.0f, -1.0f, -1.0f), XMFLOAT3(-1.0f, -1.0f, -1.0f), XMFLOAT3(-1.0f, -1.0f, -1.0f), XMFLOAT2(-1.0f, -1.0f), XMFLOAT2(-1.0f, -1.0f), XMFLOAT4(1, 1, 1, 1) }),
			Vertex({ XMFLOAT3(-1.0f, +1.0f, -1.0f), XMFLOAT3(-1.0f, -1.0f, -1.0f), XMFLOAT3(-1.0f, -1.0f, -1.0f), XMFLOAT2(-1.0f, -1.0f), XMFLOAT2(-1.0f, -1.0f), XMFLOAT4(0, 0, 0, 1) }),
			Vertex({ XMFLOAT3(+1.0f, +1.0f, -1.0f), XMFLOAT3(-1.0f, -1.0f, -1.0f), XMFLOAT3(-1.0f, -1.0f, -1.0f), XMFLOAT2(-1.0f, -1.0f), XMFLOAT2(-1.0f, -1.0f), XMFLOAT4(1, 0, 0, 1) }),
			Vertex({ XMFLOAT3(+1.0f, -1.0f, -1.0f), XMFLOAT3(-1.0f, -1.0f, -1.0f), XMFLOAT3(-1.0f, -1.0f, -1.0f), XMFLOAT2(-1.0f, -1.0f), XMFLOAT2(-1.0f, -1.0f), XMFLOAT4(0, 1, 0, 1) }),
			Vertex({ XMFLOAT3(-1.0f, -1.0f, +1.0f), XMFLOAT3(-1.0f, -1.0f, -1.0f), XMFLOAT3(-1.0f, -1.0f, -1.0f), XMFLOAT2(-1.0f, -1.0f), XMFLOAT2(-1.0f, -1.0f), XMFLOAT4(0, 0, 1, 1) }),
			Vertex({ XMFLOAT3(-1.0f, +1.0f, +1.0f), XMFLOAT3(-1.0f, -1.0f, -1.0f), XMFLOAT3(-1.0f, -1.0f, -1.0f), XMFLOAT2(-1.0f, -1.0f), XMFLOAT2(-1.0f, -1.0f), XMFLOAT4(1, 1, 0, 1) }),
			Vertex({ XMFLOAT3(+1.0f, +1.0f, +1.0f), XMFLOAT3(-1.0f, -1.0f, -1.0f), XMFLOAT3(-1.0f, -1.0f, -1.0f), XMFLOAT2(-1.0f, -1.0f), XMFLOAT2(-1.0f, -1.0f), XMFLOAT4(0, 1, 1, 1) }),
			Vertex({ XMFLOAT3(+1.0f, -1.0f, +1.0f), XMFLOAT3(-1.0f, -1.0f, -1.0f), XMFLOAT3(-1.0f, -1.0f, -1.0f), XMFLOAT2(-1.0f, -1.0f), XMFLOAT2(-1.0f, -1.0f), XMFLOAT4(1, 0, 1, 1) }) 
		};

		std::array<std::uint16_t, 36> indices =
		{
			// front face
			0, 1, 2,
			0, 2, 3,

			// back face
			4, 6, 5,
			4, 7, 6,

			// left face
			4, 5, 1,
			4, 1, 0,

			// right face
			3, 2, 6,
			3, 6, 7,

			// top face
			1, 5, 6,
			1, 6, 2,

			// bottom face
			4, 0, 3,
			4, 3, 7
		};

		const UINT vertexCount = (UINT)vertices.size();
		const UINT vbByteSize = vertexCount * sizeof(Vertex);
		
		const UINT indexCount = (UINT)indices.size();
		const UINT ibByteSize = indexCount * sizeof(std::uint16_t);

		mBoxGeo = std::make_unique<MeshGeometry>();
		mBoxGeo->Name = "boxGeo";

		D3DCreateBlob(vbByteSize, &mBoxGeo->VertexBufferCPU);
		assert(mBoxGeo->VertexBufferCPU.Get());
		CopyMemory(mBoxGeo->VertexBufferCPU->GetBufferPointer(), vertices.data(), vbByteSize);
		
		D3DCreateBlob(ibByteSize, &mBoxGeo->IndexBufferCPU);
		assert(mBoxGeo->IndexBufferCPU.Get());
		CopyMemory(mBoxGeo->IndexBufferCPU->GetBufferPointer(), indices.data(), ibByteSize);

		mBoxGeo->VertexBufferGPU = CreateDefaultBuffer(md3dDevice.Get(), mCommandList.Get(), vertices.data(), vbByteSize, mBoxGeo->VertexBufferUploader);
		mBoxGeo->IndexBufferGPU = CreateDefaultBuffer(md3dDevice.Get(), mCommandList.Get(), indices.data(), ibByteSize, mBoxGeo->IndexBufferUploader);

		mBoxGeo->VertexByteStride = sizeof(Vertex);
		mBoxGeo->VertexBufferByteSize = vbByteSize;
		mBoxGeo->IndexFormat = DXGI_FORMAT_R16_UINT;
		mBoxGeo->IndexBufferByteSize = ibByteSize;

		SubmeshGeometry submesh;
		submesh.IndexCount = 36;
		submesh.StartIndexLocation = 0;
		submesh.BaseVertexLocation = 0;

		mBoxGeo->DrawArgs["box"] = submesh;

		{
			//Microsoft::WRL::ComPtr<ID3D12Resource> VertexBufferGPU = nullptr;
			//Microsoft::WRL::ComPtr<ID3D12Resource> VertexBufferUploader = nullptr;
			//VertexBufferGPU = CreateDefaultBuffer(md3dDevice.Get(), mCommandList.Get(), vertices, vbByteSize, VertexBufferUploader);

			//D3D12_VERTEX_BUFFER_VIEW vbv;
			//vbv.BufferLocation = VertexBufferGPU->GetGPUVirtualAddress();
			//vbv.StrideInBytes = sizeof(Vertex);
			//vbv.SizeInBytes = vbByteSize;

			//D3D12_VERTEX_BUFFER_VIEW vertexBuffers[1] = { vbv };
			//mCommandList->IASetVertexBuffers(0, 1, vertexBuffers);

			//mCommandList->DrawInstanced(vertexCount, 1, startVertexLocation, 0);


			// INDICES 

			//std::uint16_t indices[] = 
			//{   
			//	// front face   
			//	0, 1, 2,   
			//	0, 2, 3,     
			//	// back face   
			//	4, 6, 5,   
			//	4, 7, 6,     
			//	// left face   
			//	4, 5, 1,   
			//	4, 1, 0,     
			//	// right face   
			//	3, 2, 6,   
			//	3, 6, 7,     
			//	// top face
			//	1, 5, 6,   
			//	1, 6, 2,     
			//	// bottom face   
			//	4, 0, 3,   
			//	4, 3, 7 
			//};

			//const UINT indexCount = 36;
			//const UINT ibByteSize = indexCount * sizeof(std::uint16_t);
			//UINT startIndexLocation = 0;

			//Microsoft::WRL::ComPtr<ID3D12Resource> IndexBufferGPU = nullptr;
			//Microsoft::WRL::ComPtr<ID3D12Resource> IndexBufferUploader = nullptr;
			//IndexBufferGPU = CreateDefaultBuffer(md3dDevice.Get(), mCommandList.Get(), indices, ibByteSize, IndexBufferUploader);

			//D3D12_INDEX_BUFFER_VIEW ibv;
			//ibv.BufferLocation = IndexBufferGPU->GetGPUVirtualAddress();
			//ibv.Format = DXGI_FORMAT_R16_UINT;
			//ibv.SizeInBytes = ibByteSize;

			//mCommandList->IASetIndexBuffer(&ibv);

			//mCommandList->DrawIndexedInstanced(indexCount, 1, startIndexLocation, startVertexLocation, 0);


			// SHADER
		}

		// std::cout << "--- RENDERER ---  : Finished Drawing Cube" << std::endl;

		
	}

//	void DX12Renderer::CreatePSO()
//	{
//		// ---- PSO ----
//
//		ZeroMemory(&psoDesc, sizeof(D3D12_GRAPHICS_PIPELINE_STATE_DESC));
//		psoDesc.InputLayout = { mInputLayout.data(), (UINT)mInputLayout.size() };
//		psoDesc.pRootSignature = mRootSignature.Get();
//		psoDesc.VS = { reinterpret_cast<BYTE*>(mvsByteCode->GetBufferPointer()), mvsByteCode->GetBufferSize() };
//		psoDesc.PS = { reinterpret_cast<BYTE*>(mpsByteCode->GetBufferPointer()), mpsByteCode->GetBufferSize() };
//		CD3DX12_RASTERIZER_DESC rasterizerDesc = CD3DX12_RASTERIZER_DESC(D3D12_DEFAULT);
//#ifdef WIREFRAME
//		rasterizerDesc.FillMode = D3D12_FILL_MODE_WIREFRAME;
//		rasterizerDesc.CullMode = D3D12_CULL_MODE_NONE;
//#endif
//		psoDesc.RasterizerState = rasterizerDesc;
//		psoDesc.BlendState = CD3DX12_BLEND_DESC(D3D12_DEFAULT);
//		psoDesc.DepthStencilState = CD3DX12_DEPTH_STENCIL_DESC(D3D12_DEFAULT);
//		psoDesc.SampleMask = UINT_MAX;
//		psoDesc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
//		psoDesc.NumRenderTargets = 1;
//		psoDesc.RTVFormats[0] = mBackBufferFormat;
//		psoDesc.SampleDesc.Count = m4xMsaaState ? 4 : 1;
//		psoDesc.SampleDesc.Quality = m4xMsaaState ? (m4xMsaaQuality - 1) : 0;
//		psoDesc.DSVFormat = mDepthStencilFormat;
//
//		md3dDevice->CreateGraphicsPipelineState(&psoDesc, IID_PPV_ARGS(&mPSO));
//
//		// std::cout << "--- RENDERER ---  : Finished Creating PSO" << std::endl;
//
//	}



	void DX12Renderer::FrameResourcesUpdate()
	{
		// Cycle through the circular frame resource array
		mCurrFrameResourceIndex = (mCurrFrameResourceIndex + 1) % gNumFrameResources;
		mCurrFrameResource = mFrameResources[mCurrFrameResourceIndex].get();
	
		// Has the GPU finished processing the commands of the current frame resource? If not, wait until the GPU has completed commands up to this fence point
		if (mCurrFrameResource->Fence != 0 && mFence->GetCompletedValue() < mCurrFrameResource->Fence)
		{
			HANDLE eventHandle = CreateEventEx(nullptr, false, false, EVENT_ALL_ACCESS);
			mFence->SetEventOnCompletion(mCurrFrameResource->Fence, eventHandle);
			WaitForSingleObject(eventHandle, INFINITE);
			CloseHandle(eventHandle);
		}

		// Update resources in mCurrFrameResource (like cbuffers)
	}


	void DX12Renderer::UpdateObjectCBs(double time)
	{
		auto currObjectCB = mCurrFrameResource->ObjectCB.get();
		for (auto& e : mAllRItems)
		{
			// Only update the cbuffer data if the constants have changed
			// Needs to be tracked per frame resource
			if (e->NumFramesDirty > 0)
			{
				XMMATRIX world = e->WorldMatrix;

				ObjectConstants objConstants;
				objConstants.World = DirectX::XMMatrixTranspose(world);
				objConstants.gTime = XMFLOAT4(time, 0, 0, 0);
				objConstants.pulseColor = XMFLOAT4(Colors::Aquamarine);

				currObjectCB->CopyData(e->ObjCBIndex, objConstants);

				// Next FrameResource needs to be updated too
				e->NumFramesDirty--;
			}
		}
	}

	void DX12Renderer::UpdateMainPassCBs(double time)
	{
		XMMATRIX view = mView;
		XMMATRIX proj = mProj;

		XMMATRIX viewProj = XMMatrixMultiply(view, proj);
		XMMATRIX invView = XMMatrixInverse(&XMMatrixDeterminant(view), view);
		XMMATRIX invProj = XMMatrixInverse(&XMMatrixDeterminant(proj), proj);
		XMMATRIX invViewProj = XMMatrixInverse(&XMMatrixDeterminant(viewProj), viewProj);

		mMainPassCB.View = XMMatrixTranspose(view);
		mMainPassCB.InvView = XMMatrixTranspose(invView);
		mMainPassCB.Proj = XMMatrixTranspose(proj);
		mMainPassCB.InvProj = XMMatrixTranspose(invProj);
		mMainPassCB.ViewProj = XMMatrixTranspose(viewProj);
		mMainPassCB.InvViewProj = XMMatrixTranspose(invViewProj);
		mMainPassCB.EyePosW = mEyePos;
		mMainPassCB.RenderTargetSize = XMFLOAT2((float)mClientWidth, (float)mClientHeight);
		mMainPassCB.InvRenderTargetSize = XMFLOAT2(1.0f / mClientWidth, 1.0f / mClientHeight);
		mMainPassCB.NearZ = 1.f;
		mMainPassCB.FarZ = 1000.f;
		mMainPassCB.TotalTime = time;
		mMainPassCB.DeltaTime = appTimer->GetDeltaTime();

		auto currPassCB = mCurrFrameResource->PassCB.get();
		currPassCB->CopyData(0, mMainPassCB);
	}


	void DX12Renderer::BuildShadersAndInputLayout()
	{
#ifndef _RENDERDOC
		
		mShaders["experimentVS"] = CompileShader(L"../../../Frost/shaders/experiment_vs.hlsl", nullptr, "VS", "vs_5_0");
		mShaders["experimentPS"] = CompileShader(L"../../../Frost/shaders/experiment_ps.hlsl", nullptr, "PS", "ps_5_0");

		mShaders["identityVS"] = CompileShader(L"../../../Frost/shaders/identity_vs.hlsl", nullptr, "VS", "vs_5_0");
		mShaders["identityPS"] = CompileShader(L"../../../Frost/shaders/identity_ps.hlsl", nullptr, "PS", "ps_5_0");

#else

		mShaders["experimentVS"] = CompileShader(L"Frost/shaders/experiment_vs.hlsl", nullptr, "VS", "vs_5_0");
		mShaders["experimentPS"] = CompileShader(L"Frost/shaders/experiment_ps.hlsl", nullptr, "PS", "ps_5_0");

		mShaders["identityVS"] = CompileShader(L"Frost/shaders/identity_vs.hlsl", nullptr, "VS", "vs_5_0");
		mShaders["identityPS"] = CompileShader(L"Frost/shaders/identity_ps.hlsl", nullptr, "PS", "ps_5_0");

#endif // _RENDERDOC
		mInputLayout =
		{
			{"POSITION",    0, DXGI_FORMAT_R32G32B32_FLOAT,           0, 0,  D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
			{"TANGENT",     0, DXGI_FORMAT_R32G32B32_FLOAT,           0, 12, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
			{"NORMAL",      0, DXGI_FORMAT_R32G32B32_FLOAT,           0, 24, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
			{"TEXCOORD[0]", 0, DXGI_FORMAT::DXGI_FORMAT_R32G32_FLOAT, 0, 36, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
			{"TEXCOORD[1]", 0, DXGI_FORMAT::DXGI_FORMAT_R32G32_FLOAT, 0, 44, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
			{"COLOR",	    0, DXGI_FORMAT_R32G32B32A32_FLOAT,        0, 52, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0}
		};
	}


	void DX12Renderer::BuildShapeGeometry()
	{
		DX12GeometryGenerator geoGen;
		DX12GeometryGenerator::MeshData cube = geoGen.CreateCube(1.5f, 0.5f, 1.5f, 3);
		DX12GeometryGenerator::MeshData grid = geoGen.CreateGrid(20.0f, 30.0f, 60, 40);
		DX12GeometryGenerator::MeshData sphere = geoGen.CreateSphere(0.5f, 20, 20);
		DX12GeometryGenerator::MeshData cylinder = geoGen.CreateCylinder(0.5f, 0.3f, 3.0f, 20, 20);

		//
		// We are concatenating all the geometry into one big vertex/index buffer.  So
		// define the regions in the buffer each submesh covers.
		//

		// Cache the vertex offsets to each object in the concatenated vertex buffer.
		UINT boxVertexOffset = 0;
		UINT gridVertexOffset = (UINT)cube.Vertices.size();
		UINT sphereVertexOffset = gridVertexOffset + (UINT)grid.Vertices.size();
		UINT cylinderVertexOffset = sphereVertexOffset + (UINT)sphere.Vertices.size();

		// Cache the starting index for each object in the concatenated index buffer.
		UINT boxIndexOffset = 0;
		UINT gridIndexOffset = (UINT)cube.Indices32.size();
		UINT sphereIndexOffset = gridIndexOffset + (UINT)grid.Indices32.size();
		UINT cylinderIndexOffset = sphereIndexOffset + (UINT)sphere.Indices32.size();

		// Define the SubmeshGeometry that cover different 
		// regions of the vertex/index buffers.

		SubmeshGeometry boxSubmesh;
		boxSubmesh.IndexCount = (UINT)cube.Indices32.size();
		boxSubmesh.StartIndexLocation = boxIndexOffset;
		boxSubmesh.BaseVertexLocation = boxVertexOffset;

		SubmeshGeometry gridSubmesh;
		gridSubmesh.IndexCount = (UINT)grid.Indices32.size();
		gridSubmesh.StartIndexLocation = gridIndexOffset;
		gridSubmesh.BaseVertexLocation = gridVertexOffset;

		SubmeshGeometry sphereSubmesh;
		sphereSubmesh.IndexCount = (UINT)sphere.Indices32.size();
		sphereSubmesh.StartIndexLocation = sphereIndexOffset;
		sphereSubmesh.BaseVertexLocation = sphereVertexOffset;

		SubmeshGeometry cylinderSubmesh;
		cylinderSubmesh.IndexCount = (UINT)cylinder.Indices32.size();
		cylinderSubmesh.StartIndexLocation = cylinderIndexOffset;
		cylinderSubmesh.BaseVertexLocation = cylinderVertexOffset;

		//
		// Extract the vertex elements we are interested in and pack the
		// vertices of all the meshes into one vertex buffer.
		//

		auto totalVertexCount =
			cube.Vertices.size() +
			grid.Vertices.size() +
			sphere.Vertices.size() +
			cylinder.Vertices.size();

		std::vector<Vertex> vertices(totalVertexCount);

		UINT k = 0;
		for (size_t i = 0; i < cube.Vertices.size(); ++i, ++k)
		{
			vertices[k].Pos = cube.Vertices[i].Position;
			vertices[k].Color = XMFLOAT4(DirectX::Colors::DarkGreen);
		}

		for (size_t i = 0; i < grid.Vertices.size(); ++i, ++k)
		{
			vertices[k].Pos = grid.Vertices[i].Position;
			vertices[k].Color = XMFLOAT4(DirectX::Colors::ForestGreen);
		}

		for (size_t i = 0; i < sphere.Vertices.size(); ++i, ++k)
		{
			vertices[k].Pos = sphere.Vertices[i].Position;
			vertices[k].Color = XMFLOAT4(DirectX::Colors::Crimson);
		}

		for (size_t i = 0; i < cylinder.Vertices.size(); ++i, ++k)
		{
			vertices[k].Pos = cylinder.Vertices[i].Position;
			vertices[k].Color = XMFLOAT4(DirectX::Colors::SteelBlue);
		}

		std::vector<std::uint16_t> indices;
		indices.insert(indices.end(), std::begin(cube.GetIndices16()), std::end(cube.GetIndices16()));
		indices.insert(indices.end(), std::begin(grid.GetIndices16()), std::end(grid.GetIndices16()));
		indices.insert(indices.end(), std::begin(sphere.GetIndices16()), std::end(sphere.GetIndices16()));
		indices.insert(indices.end(), std::begin(cylinder.GetIndices16()), std::end(cylinder.GetIndices16()));

		const UINT vbByteSize = (UINT)vertices.size() * sizeof(Vertex);
		const UINT ibByteSize = (UINT)indices.size() * sizeof(std::uint16_t);

		auto geo = std::make_unique<MeshGeometry>();
		geo->Name = "shapeGeo";

		D3DCreateBlob(vbByteSize, &geo->VertexBufferCPU);
		CopyMemory(geo->VertexBufferCPU->GetBufferPointer(), vertices.data(), vbByteSize);
		assert(geo->VertexBufferCPU.Get());

		D3DCreateBlob(ibByteSize, &geo->IndexBufferCPU);
		CopyMemory(geo->IndexBufferCPU->GetBufferPointer(), indices.data(), ibByteSize);
		assert(geo->IndexBufferCPU.Get());

		geo->VertexBufferGPU = CreateDefaultBuffer(md3dDevice.Get(),
			mCommandList.Get(), vertices.data(), vbByteSize, geo->VertexBufferUploader);
		assert(geo->VertexBufferUploader.Get());

		geo->IndexBufferGPU = CreateDefaultBuffer(md3dDevice.Get(),
			mCommandList.Get(), indices.data(), ibByteSize, geo->IndexBufferUploader);
		assert(geo->IndexBufferUploader.Get());

		geo->VertexByteStride = sizeof(Vertex);
		geo->VertexBufferByteSize = vbByteSize;
		geo->IndexFormat = DXGI_FORMAT_R16_UINT;
		geo->IndexBufferByteSize = ibByteSize;

		geo->DrawArgs["cube"] = boxSubmesh;
		geo->DrawArgs["grid"] = gridSubmesh;
		geo->DrawArgs["sphere"] = sphereSubmesh;
		geo->DrawArgs["cylinder"] = cylinderSubmesh;

		mGeometries[geo->Name] = std::move(geo);

		std::cout << "--- RENDERER ---  : Built Shape Geometry in scene" << std::endl;
	}


	void DX12Renderer::BuildRenderItems()
	{
		mAllRItems.clear();
		mShaderRenderItems.clear();
		mOpaqueRItems.clear();
		int iteration = 0;
		for (const auto& sceneItemEntry : mSceneItems)
		{
			auto& sceneItem = sceneItemEntry.second;
			auto rItem = std::make_unique<RenderItem>(gNumFrameResources);
			rItem->WorldMatrix = XMMatrixRotationX(sceneItem->GetRotation().x) * XMMatrixRotationY(sceneItem->GetRotation().y) * XMMatrixRotationZ(sceneItem->GetRotation().z) * 
								 XMMatrixScaling(sceneItem->GetScale().x, sceneItem->GetScale().y, sceneItem->GetScale().z) *
								 XMMatrixTranslation(sceneItem->GetPos().x, sceneItem->GetPos().y, sceneItem->GetPos().z);
			rItem->ObjCBIndex = iteration;
			rItem->Geo = mGeometries["shapeGeo"].get();
			rItem->PrimitiveType = D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST;
			rItem->IndexCount = rItem->Geo->DrawArgs[sceneItem->GetPrimitiveType()].IndexCount;
			rItem->StartIndexLocation = rItem->Geo->DrawArgs[sceneItem->GetPrimitiveType()].StartIndexLocation;
			rItem->BaseVertexLocation = rItem->Geo->DrawArgs[sceneItem->GetPrimitiveType()].BaseVertexLocation;
			rItem->shader = sceneItem->GetShader();
			mAllRItems.push_back(std::move(rItem));

			std::cout << "added custom scene item" << std::endl;

			iteration++;
		}

		auto boxRitem = std::make_unique<RenderItem>(gNumFrameResources);
		boxRitem->WorldMatrix = XMMatrixScaling(2.0f, 2.0f, 2.0f) * XMMatrixTranslation(0.0f, 0.5f, 0.0f);
		boxRitem->ObjCBIndex = 0 + iteration;
		boxRitem->Geo = mGeometries["shapeGeo"].get();
		boxRitem->PrimitiveType = D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST;
		boxRitem->IndexCount = boxRitem->Geo->DrawArgs["cube"].IndexCount;
		boxRitem->StartIndexLocation = boxRitem->Geo->DrawArgs["cube"].StartIndexLocation;
		boxRitem->BaseVertexLocation = boxRitem->Geo->DrawArgs["cube"].BaseVertexLocation;
		boxRitem->shader = "experiment";
		mAllRItems.push_back(std::move(boxRitem));

		auto gridRitem = std::make_unique<RenderItem>(gNumFrameResources);
		gridRitem->WorldMatrix = XMMatrixIdentity();
		gridRitem->ObjCBIndex = 1 + iteration;
		gridRitem->Geo = mGeometries["shapeGeo"].get();
		gridRitem->PrimitiveType = D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST;
		gridRitem->IndexCount = gridRitem->Geo->DrawArgs["grid"].IndexCount;
		gridRitem->StartIndexLocation = gridRitem->Geo->DrawArgs["grid"].StartIndexLocation;
		gridRitem->BaseVertexLocation = gridRitem->Geo->DrawArgs["grid"].BaseVertexLocation;
		gridRitem->shader = "experiment";
		mAllRItems.push_back(std::move(gridRitem));

		UINT objCBIndex = 2 + iteration;
		for (int i = 0; i < 5; ++i)
		{
			auto leftCylRitem = std::make_unique<RenderItem>(gNumFrameResources);
			auto rightCylRitem = std::make_unique<RenderItem>(gNumFrameResources);
			auto leftSphereRitem = std::make_unique<RenderItem>(gNumFrameResources);
			auto rightSphereRitem = std::make_unique<RenderItem>(gNumFrameResources);

			XMMATRIX leftCylWorld = XMMatrixTranslation(-5.0f, 1.5f, -10.0f + i * 5.0f);
			XMMATRIX rightCylWorld = XMMatrixTranslation(+5.0f, 1.5f, -10.0f + i * 5.0f);

			XMMATRIX leftSphereWorld = XMMatrixTranslation(-5.0f, 3.5f, -10.0f + i * 5.0f);
			XMMATRIX rightSphereWorld = XMMatrixTranslation(+5.0f, 3.5f, -10.0f + i * 5.0f);

			leftCylRitem->WorldMatrix = rightCylWorld;
			leftCylRitem->ObjCBIndex = objCBIndex++;
			leftCylRitem->Geo = mGeometries["shapeGeo"].get();
			leftCylRitem->PrimitiveType = D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST;
			leftCylRitem->IndexCount = leftCylRitem->Geo->DrawArgs["cylinder"].IndexCount;
			leftCylRitem->StartIndexLocation = leftCylRitem->Geo->DrawArgs["cylinder"].StartIndexLocation;
			leftCylRitem->BaseVertexLocation = leftCylRitem->Geo->DrawArgs["cylinder"].BaseVertexLocation;

			rightCylRitem->WorldMatrix = leftCylWorld;
			rightCylRitem->ObjCBIndex = objCBIndex++;
			rightCylRitem->Geo = mGeometries["shapeGeo"].get();
			rightCylRitem->PrimitiveType = D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST;
			rightCylRitem->IndexCount = rightCylRitem->Geo->DrawArgs["cylinder"].IndexCount;
			rightCylRitem->StartIndexLocation = rightCylRitem->Geo->DrawArgs["cylinder"].StartIndexLocation;
			rightCylRitem->BaseVertexLocation = rightCylRitem->Geo->DrawArgs["cylinder"].BaseVertexLocation;

			leftSphereRitem->WorldMatrix = leftSphereWorld;
			leftSphereRitem->ObjCBIndex = objCBIndex++;
			leftSphereRitem->Geo = mGeometries["shapeGeo"].get();
			leftSphereRitem->PrimitiveType = D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST;
			leftSphereRitem->IndexCount = leftSphereRitem->Geo->DrawArgs["sphere"].IndexCount;
			leftSphereRitem->StartIndexLocation = leftSphereRitem->Geo->DrawArgs["sphere"].StartIndexLocation;
			leftSphereRitem->BaseVertexLocation = leftSphereRitem->Geo->DrawArgs["sphere"].BaseVertexLocation;

			rightSphereRitem->WorldMatrix = rightSphereWorld;
			rightSphereRitem->ObjCBIndex = objCBIndex++;
			rightSphereRitem->Geo = mGeometries["shapeGeo"].get();
			rightSphereRitem->PrimitiveType = D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST;
			rightSphereRitem->IndexCount = rightSphereRitem->Geo->DrawArgs["sphere"].IndexCount;
			rightSphereRitem->StartIndexLocation = rightSphereRitem->Geo->DrawArgs["sphere"].StartIndexLocation;
			rightSphereRitem->BaseVertexLocation = rightSphereRitem->Geo->DrawArgs["sphere"].BaseVertexLocation;

			mAllRItems.push_back(std::move(leftCylRitem));
			mAllRItems.push_back(std::move(rightCylRitem));
			mAllRItems.push_back(std::move(leftSphereRitem));
			mAllRItems.push_back(std::move(rightSphereRitem));
		}

		// All the render items are opaque.
		for (auto& e : mAllRItems)
		{
			std::cout << "RENDERER ------ : " << e->shader << std::endl;
			mShaderRenderItems[e->shader].push_back(e.get());
			mOpaqueRItems.push_back(e.get());
		}

		std::cout << "--- RENDERER ---  : Render Items built" << std::endl;
	}

	void DX12Renderer::BuildDescriptorHeaps()
	{
		UINT objCount = (UINT)mOpaqueRItems.size();

		// Need a CBV descriptor for each object for each frame resource,
		// +1 for the perPass CBV for each frame resource.
		UINT numDescriptors = (objCount + 1) * gNumFrameResources;

		// Save an offset to the start of the pass CBVs.  These are the last 3 descriptors.
		mPassCbvOffset = objCount * gNumFrameResources;

		D3D12_DESCRIPTOR_HEAP_DESC cbvHeapDesc;
		cbvHeapDesc.NumDescriptors = numDescriptors;
		cbvHeapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
		cbvHeapDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
		cbvHeapDesc.NodeMask = 0;
		md3dDevice->CreateDescriptorHeap(&cbvHeapDesc, IID_PPV_ARGS(&mCbvHeap));
		assert(mCbvHeap.Get());

		std::cout << "--- RENDERER ---  : Built Descriptor heaps for scene" << std::endl;
	}

	void DX12Renderer::BuildConstantBufferViews()
	{
		UINT objCBByteSize = DX12UploadBuffer<ObjectConstants>::CalcConstantBufferByteSize(sizeof(ObjectConstants));

		UINT objCount = (UINT)mOpaqueRItems.size();

		// Need a CBV descriptor for each object for each frame resource.
		for (int frameIndex = 0; frameIndex < gNumFrameResources; ++frameIndex)
		{
			auto objectCB = mFrameResources[frameIndex]->ObjectCB->Resource();
			for (UINT i = 0; i < objCount; ++i)
			{
				D3D12_GPU_VIRTUAL_ADDRESS cbAddress = objectCB->GetGPUVirtualAddress();

				// Offset to the ith object constant buffer in the buffer.
				cbAddress += i * objCBByteSize;

				// Offset to the object cbv in the descriptor heap.
				int heapIndex = frameIndex * objCount + i;
				auto handle = CD3DX12_CPU_DESCRIPTOR_HANDLE(mCbvHeap->GetCPUDescriptorHandleForHeapStart());
				handle.Offset(heapIndex, mCbvSrvUavDescriptorSize);

				D3D12_CONSTANT_BUFFER_VIEW_DESC cbvDesc;
				cbvDesc.BufferLocation = cbAddress;
				cbvDesc.SizeInBytes = objCBByteSize;

				md3dDevice->CreateConstantBufferView(&cbvDesc, handle);
			}
		}

		UINT passCBByteSize = DX12UploadBuffer<ObjectConstants>::CalcConstantBufferByteSize(sizeof(PassConstants));

		// Last three descriptors are the pass CBVs for each frame resource.
		for (int frameIndex = 0; frameIndex < gNumFrameResources; ++frameIndex)
		{
			auto passCB = mFrameResources[frameIndex]->PassCB->Resource();
			D3D12_GPU_VIRTUAL_ADDRESS cbAddress = passCB->GetGPUVirtualAddress();

			// Offset to the pass cbv in the descriptor heap.
			int heapIndex = mPassCbvOffset + frameIndex;
			auto handle = CD3DX12_CPU_DESCRIPTOR_HANDLE(mCbvHeap->GetCPUDescriptorHandleForHeapStart());
			handle.Offset(heapIndex, mCbvSrvUavDescriptorSize);

			D3D12_CONSTANT_BUFFER_VIEW_DESC cbvDesc;
			cbvDesc.BufferLocation = cbAddress;
			cbvDesc.SizeInBytes = passCBByteSize;

			md3dDevice->CreateConstantBufferView(&cbvDesc, handle);
		}
	
		std::cout << "--- RENDERER ---  : Built Constant Buffer views" << std::endl;
	}

	void DX12Renderer::DrawRenderItems(ID3D12GraphicsCommandList* cmdList, const std::vector<RenderItem*>& ritems)
	{
		UINT objCBByteSize = DX12UploadBuffer<ObjectConstants>::CalcConstantBufferByteSize(sizeof(ObjectConstants));

		auto objectCB = mCurrFrameResource->ObjectCB->Resource();

		for (const auto& renderItemPair : mShaderRenderItems)
		{
			cmdList->SetPipelineState(mPSOs[renderItemPair.first].Get());
			auto& renderItemVector = renderItemPair.second;
			for (size_t i = 0; i < renderItemVector.size(); ++i)
			{
				auto ri = renderItemVector[i];

				if (ri->BaseVertexLocation >= 0)
				{
					cmdList->IASetVertexBuffers(0, 1, &ri->Geo->VertexBufferView());
					cmdList->IASetIndexBuffer(&ri->Geo->IndexBufferView());
					cmdList->IASetPrimitiveTopology(ri->PrimitiveType);

					// Offset to the CBV in the descriptor heap for this object and for this frame resource.
					UINT cbvIndex = mCurrFrameResourceIndex * (UINT)mOpaqueRItems.size() + ri->ObjCBIndex;
					auto cbvHandle = CD3DX12_GPU_DESCRIPTOR_HANDLE(mCbvHeap->GetGPUDescriptorHandleForHeapStart());
					cbvHandle.Offset(cbvIndex, mCbvSrvUavDescriptorSize);

					cmdList->SetGraphicsRootDescriptorTable(0, cbvHandle);

					cmdList->DrawIndexedInstanced(ri->IndexCount, 1, ri->StartIndexLocation, ri->BaseVertexLocation, 0);
				}
			}
		}

		// For each render item...
		//for (size_t i = 0; i < ritems.size(); ++i)
		//{
		//	auto ri = ritems[i];

		//	cmdList->IASetVertexBuffers(0, 1, &ri->Geo->VertexBufferView());
		//	cmdList->IASetIndexBuffer(&ri->Geo->IndexBufferView());
		//	cmdList->IASetPrimitiveTopology(ri->PrimitiveType);

		//	// Offset to the CBV in the descriptor heap for this object and for this frame resource.
		//	UINT cbvIndex = mCurrFrameResourceIndex * (UINT)mOpaqueRItems.size() + ri->ObjCBIndex;
		//	auto cbvHandle = CD3DX12_GPU_DESCRIPTOR_HANDLE(mCbvHeap->GetGPUDescriptorHandleForHeapStart());
		//	cbvHandle.Offset(cbvIndex, mCbvSrvUavDescriptorSize);

		//	cmdList->SetGraphicsRootDescriptorTable(0, cbvHandle);

		//	cmdList->DrawIndexedInstanced(ri->IndexCount, 1, ri->StartIndexLocation, ri->BaseVertexLocation, 0);
		//}
	}

	void DX12Renderer::BuildFrameResources()
	{
		mFrameResources.clear();
		for (int i = 0; i < gNumFrameResources; ++i)
		{
			mFrameResources.push_back(std::make_unique<FrameResource>(md3dDevice.Get(),
				1, (UINT)mAllRItems.size()));
		}
	}


	void DX12Renderer::BuildPSOs()
	{
		D3D12_GRAPHICS_PIPELINE_STATE_DESC opaquePsoDesc;

		//
		// PSO for opaque objects.
		//
		ZeroMemory(&opaquePsoDesc, sizeof(D3D12_GRAPHICS_PIPELINE_STATE_DESC));
		opaquePsoDesc.InputLayout = { mInputLayout.data(), (UINT)mInputLayout.size() };
		opaquePsoDesc.pRootSignature = mRootSignature.Get();
		opaquePsoDesc.VS =
		{
			reinterpret_cast<BYTE*>(mShaders["identityVS"]->GetBufferPointer()),
			mShaders["identityVS"]->GetBufferSize()
		};
		opaquePsoDesc.PS =
		{
			reinterpret_cast<BYTE*>(mShaders["identityPS"]->GetBufferPointer()),
			mShaders["identityPS"]->GetBufferSize()
		};
		opaquePsoDesc.RasterizerState = CD3DX12_RASTERIZER_DESC(D3D12_DEFAULT);

		opaquePsoDesc.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
		opaquePsoDesc.RasterizerState.CullMode = D3D12_CULL_MODE_BACK;

#ifdef WIREFRAME
		opaquePsoDesc.RasterizerState.FillMode = D3D12_FILL_MODE_WIREFRAME;
		opaquePsoDesc.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
#endif
		opaquePsoDesc.BlendState = CD3DX12_BLEND_DESC(D3D12_DEFAULT);
		opaquePsoDesc.DepthStencilState = CD3DX12_DEPTH_STENCIL_DESC(D3D12_DEFAULT);
		opaquePsoDesc.SampleMask = UINT_MAX;
		opaquePsoDesc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
		opaquePsoDesc.NumRenderTargets = 1;
		opaquePsoDesc.RTVFormats[0] = mBackBufferFormat;
		opaquePsoDesc.SampleDesc.Count = m4xMsaaState ? 4 : 1;
		opaquePsoDesc.SampleDesc.Quality = m4xMsaaState ? (m4xMsaaQuality - 1) : 0;
		opaquePsoDesc.DSVFormat = mDepthStencilFormat;
		md3dDevice->CreateGraphicsPipelineState(&opaquePsoDesc, IID_PPV_ARGS(&mPSOs["identity"]));


		//
		// PSO for opaque wireframe objects.
		//

		D3D12_GRAPHICS_PIPELINE_STATE_DESC opaqueExperimentPsoDesc = opaquePsoDesc;
		opaqueExperimentPsoDesc.VS =
		{
			reinterpret_cast<BYTE*>(mShaders["experimentVS"]->GetBufferPointer()),
			mShaders["experimentVS"]->GetBufferSize()
		};
		opaqueExperimentPsoDesc.PS =
		{
			reinterpret_cast<BYTE*>(mShaders["experimentPS"]->GetBufferPointer()),
			mShaders["experimentPS"]->GetBufferSize()
		};		md3dDevice->CreateGraphicsPipelineState(&opaqueExperimentPsoDesc, IID_PPV_ARGS(&mPSOs["experiment"]));
	}
}

