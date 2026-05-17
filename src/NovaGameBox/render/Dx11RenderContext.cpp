#include "render/Dx11RenderContext.h"

#include "common/ComPtrUtil.h"

#include <D3Dcompiler.h>
#include <algorithm>
#include <cstring>

namespace
{
struct BrowserVertex
{
    float x;
    float y;
    float z;
    float u;
    float v;
};

const char* kBrowserVertexShader = R"(
struct VS_IN
{
    float3 pos : POSITION;
    float2 uv : TEXCOORD0;
};

struct VS_OUT
{
    float4 pos : SV_POSITION;
    float2 uv : TEXCOORD0;
};

VS_OUT main(VS_IN input)
{
    VS_OUT output;
    output.pos = float4(input.pos, 1.0f);
    output.uv = input.uv;
    return output;
}
)";

const char* kBrowserPixelShader = R"(
Texture2D browserTexture : register(t0);
SamplerState browserSampler : register(s0);

float4 main(float4 pos : SV_POSITION, float2 uv : TEXCOORD0) : SV_TARGET
{
    return browserTexture.Sample(browserSampler, uv);
}
)";
}

bool Dx11RenderContext::Create(HWND hwnd, int width, int height)
{
    hwnd_ = hwnd;
    width_ = width;
    height_ = height;

    DXGI_SWAP_CHAIN_DESC desc = {};
    desc.BufferCount = 2;
    desc.BufferDesc.Width = width_;
    desc.BufferDesc.Height = height_;
    desc.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    desc.OutputWindow = hwnd_;
    desc.SampleDesc.Count = 1;
    desc.Windowed = TRUE;
    desc.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    D3D_FEATURE_LEVEL featureLevels[] = {
        D3D_FEATURE_LEVEL_11_0,
        D3D_FEATURE_LEVEL_10_0
    };
    D3D_FEATURE_LEVEL selectedFeatureLevel = D3D_FEATURE_LEVEL_11_0;

    const HRESULT hr = D3D11CreateDeviceAndSwapChain(
        nullptr,
        D3D_DRIVER_TYPE_HARDWARE,
        nullptr,
        0,
        featureLevels,
        2,
        D3D11_SDK_VERSION,
        &desc,
        &swapChain_,
        &device_,
        &selectedFeatureLevel,
        &context_);

    if (FAILED(hr))
    {
        return false;
    }

    if (!CreateBackBufferViews())
    {
        return false;
    }

    ApplyViewport();
    return true;
}

void Dx11RenderContext::Resize(int width, int height)
{
    const int nextWidth = std::max(1, width);
    const int nextHeight = std::max(1, height);
    if (nextWidth == width_ && nextHeight == height_)
    {
        return;
    }

    width_ = nextWidth;
    height_ = nextHeight;

    if (!swapChain_ || !device_)
    {
        ApplyViewport();
        return;
    }

    if (context_)
    {
        ID3D11RenderTargetView* nullRenderTarget = nullptr;
        context_->OMSetRenderTargets(1, &nullRenderTarget, nullptr);
    }

    SafeRelease(renderTargetView_);
    const HRESULT hr = swapChain_->ResizeBuffers(0, static_cast<UINT>(width_), static_cast<UINT>(height_), DXGI_FORMAT_UNKNOWN, 0);
    if (FAILED(hr))
    {
        return;
    }

    CreateBackBufferViews();
    ApplyViewport();
}

void Dx11RenderContext::Destroy()
{
    ReleaseBrowserResources();
    SafeRelease(renderTargetView_);
    SafeRelease(swapChain_);
    SafeRelease(context_);
    SafeRelease(device_);
    hwnd_ = nullptr;
    width_ = 0;
    height_ = 0;
}

void Dx11RenderContext::BeginFrame(float r, float g, float b, float a)
{
    if (!context_ || !renderTargetView_)
    {
        return;
    }

    const float color[] = { r, g, b, a };
    context_->OMSetRenderTargets(1, &renderTargetView_, nullptr);
    ApplyViewport();
    context_->ClearRenderTargetView(renderTargetView_, color);
}

void Dx11RenderContext::DrawBgraFrame(const unsigned char* pixels, int width, int height)
{
    if (!context_ || !pixels || width <= 0 || height <= 0)
    {
        return;
    }

    if (!EnsureBrowserPipeline() || !EnsureBrowserResources(width, height))
    {
        return;
    }

    D3D11_MAPPED_SUBRESOURCE mapped = {};
    if (FAILED(context_->Map(browserTexture_, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped)))
    {
        return;
    }

    const size_t sourcePitch = static_cast<size_t>(width) * 4;
    const unsigned char* source = pixels;
    unsigned char* destination = static_cast<unsigned char*>(mapped.pData);
    for (int row = 0; row < height; ++row)
    {
        std::memcpy(destination + static_cast<size_t>(row) * mapped.RowPitch, source + static_cast<size_t>(row) * sourcePitch, sourcePitch);
    }
    context_->Unmap(browserTexture_, 0);

    const UINT stride = sizeof(BrowserVertex);
    const UINT offset = 0;
    context_->IASetInputLayout(browserInputLayout_);
    context_->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
    context_->IASetVertexBuffers(0, 1, &browserVertexBuffer_, &stride, &offset);
    context_->VSSetShader(browserVertexShader_, nullptr, 0);
    context_->PSSetShader(browserPixelShader_, nullptr, 0);
    context_->PSSetSamplers(0, 1, &browserSampler_);
    context_->PSSetShaderResources(0, 1, &browserTextureView_);
    ApplyViewport();
    context_->Draw(4, 0);

    ID3D11ShaderResourceView* nullView = nullptr;
    context_->PSSetShaderResources(0, 1, &nullView);
}

void Dx11RenderContext::EndFrame()
{
    if (swapChain_)
    {
        swapChain_->Present(1, 0);
    }
}

ID3D11Device* Dx11RenderContext::GetDevice() const
{
    return device_;
}

ID3D11DeviceContext* Dx11RenderContext::GetDeviceContext() const
{
    return context_;
}

IDXGISwapChain* Dx11RenderContext::GetSwapChain() const
{
    return swapChain_;
}

bool Dx11RenderContext::CreateBackBufferViews()
{
    ID3D11Texture2D* backBuffer = nullptr;
    HRESULT hr = swapChain_->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&backBuffer));
    if (FAILED(hr))
    {
        return false;
    }

    hr = device_->CreateRenderTargetView(backBuffer, nullptr, &renderTargetView_);
    SafeRelease(backBuffer);
    return SUCCEEDED(hr);
}

void Dx11RenderContext::ApplyViewport()
{
    if (!context_)
    {
        return;
    }

    D3D11_VIEWPORT viewport = {};
    viewport.TopLeftX = 0.0f;
    viewport.TopLeftY = 0.0f;
    viewport.Width = static_cast<FLOAT>(std::max(1, width_));
    viewport.Height = static_cast<FLOAT>(std::max(1, height_));
    viewport.MinDepth = 0.0f;
    viewport.MaxDepth = 1.0f;
    context_->RSSetViewports(1, &viewport);
}

bool Dx11RenderContext::EnsureBrowserResources(int width, int height)
{
    if (browserTexture_ && browserTextureView_ && browserTextureWidth_ == width && browserTextureHeight_ == height)
    {
        return true;
    }

    SafeRelease(browserTextureView_);
    SafeRelease(browserTexture_);

    D3D11_TEXTURE2D_DESC desc = {};
    desc.Width = static_cast<UINT>(width);
    desc.Height = static_cast<UINT>(height);
    desc.MipLevels = 1;
    desc.ArraySize = 1;
    desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    desc.SampleDesc.Count = 1;
    desc.Usage = D3D11_USAGE_DYNAMIC;
    desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;

    if (FAILED(device_->CreateTexture2D(&desc, nullptr, &browserTexture_)))
    {
        return false;
    }

    if (FAILED(device_->CreateShaderResourceView(browserTexture_, nullptr, &browserTextureView_)))
    {
        SafeRelease(browserTexture_);
        return false;
    }

    browserTextureWidth_ = width;
    browserTextureHeight_ = height;
    return true;
}

bool Dx11RenderContext::EnsureBrowserPipeline()
{
    if (browserVertexShader_ && browserPixelShader_ && browserInputLayout_ && browserVertexBuffer_ && browserSampler_)
    {
        return true;
    }

    ID3DBlob* vertexShaderBlob = nullptr;
    ID3DBlob* pixelShaderBlob = nullptr;
    ID3DBlob* errorBlob = nullptr;

    HRESULT hr = D3DCompile(
        kBrowserVertexShader,
        std::strlen(kBrowserVertexShader),
        nullptr,
        nullptr,
        nullptr,
        "main",
        "vs_4_0",
        0,
        0,
        &vertexShaderBlob,
        &errorBlob);
    SafeRelease(errorBlob);
    if (FAILED(hr))
    {
        return false;
    }

    hr = D3DCompile(
        kBrowserPixelShader,
        std::strlen(kBrowserPixelShader),
        nullptr,
        nullptr,
        nullptr,
        "main",
        "ps_4_0",
        0,
        0,
        &pixelShaderBlob,
        &errorBlob);
    SafeRelease(errorBlob);
    if (FAILED(hr))
    {
        SafeRelease(vertexShaderBlob);
        return false;
    }

    hr = device_->CreateVertexShader(vertexShaderBlob->GetBufferPointer(), vertexShaderBlob->GetBufferSize(), nullptr, &browserVertexShader_);
    if (SUCCEEDED(hr))
    {
        hr = device_->CreatePixelShader(pixelShaderBlob->GetBufferPointer(), pixelShaderBlob->GetBufferSize(), nullptr, &browserPixelShader_);
    }

    D3D11_INPUT_ELEMENT_DESC inputElements[] = {
        { "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0 }
    };

    if (SUCCEEDED(hr))
    {
        hr = device_->CreateInputLayout(
            inputElements,
            2,
            vertexShaderBlob->GetBufferPointer(),
            vertexShaderBlob->GetBufferSize(),
            &browserInputLayout_);
    }

    const BrowserVertex vertices[] = {
        { -1.0f,  1.0f, 0.0f, 0.0f, 0.0f },
        {  1.0f,  1.0f, 0.0f, 1.0f, 0.0f },
        { -1.0f, -1.0f, 0.0f, 0.0f, 1.0f },
        {  1.0f, -1.0f, 0.0f, 1.0f, 1.0f }
    };

    D3D11_BUFFER_DESC vertexBufferDesc = {};
    vertexBufferDesc.ByteWidth = sizeof(vertices);
    vertexBufferDesc.Usage = D3D11_USAGE_IMMUTABLE;
    vertexBufferDesc.BindFlags = D3D11_BIND_VERTEX_BUFFER;

    D3D11_SUBRESOURCE_DATA vertexData = {};
    vertexData.pSysMem = vertices;
    if (SUCCEEDED(hr))
    {
        hr = device_->CreateBuffer(&vertexBufferDesc, &vertexData, &browserVertexBuffer_);
    }

    D3D11_SAMPLER_DESC samplerDesc = {};
    samplerDesc.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    samplerDesc.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
    samplerDesc.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
    samplerDesc.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    samplerDesc.MaxLOD = D3D11_FLOAT32_MAX;
    if (SUCCEEDED(hr))
    {
        hr = device_->CreateSamplerState(&samplerDesc, &browserSampler_);
    }

    SafeRelease(vertexShaderBlob);
    SafeRelease(pixelShaderBlob);

    if (FAILED(hr))
    {
        ReleaseBrowserResources();
        return false;
    }

    return true;
}

void Dx11RenderContext::ReleaseBrowserResources()
{
    SafeRelease(browserTextureView_);
    SafeRelease(browserTexture_);
    SafeRelease(browserSampler_);
    SafeRelease(browserVertexShader_);
    SafeRelease(browserPixelShader_);
    SafeRelease(browserInputLayout_);
    SafeRelease(browserVertexBuffer_);
    browserTextureWidth_ = 0;
    browserTextureHeight_ = 0;
}
