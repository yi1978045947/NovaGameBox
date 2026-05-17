#pragma once

#include <Windows.h>
#include <D3D11.h>
#include <DXGI.h>

class Dx11RenderContext final
{
public:
    bool Create(HWND hwnd, int width, int height);
    void Resize(int width, int height);
    void Destroy();

    void BeginFrame(float r, float g, float b, float a);
    void DrawBgraFrame(const unsigned char* pixels, int width, int height);
    void EndFrame();

    ID3D11Device* GetDevice() const;
    ID3D11DeviceContext* GetDeviceContext() const;
    IDXGISwapChain* GetSwapChain() const;

private:
    bool CreateBackBufferViews();
    void ApplyViewport();
    bool EnsureBrowserResources(int width, int height);
    bool EnsureBrowserPipeline();
    void ReleaseBrowserResources();

    HWND hwnd_ = nullptr;
    int width_ = 0;
    int height_ = 0;
    ID3D11Device* device_ = nullptr;
    ID3D11DeviceContext* context_ = nullptr;
    IDXGISwapChain* swapChain_ = nullptr;
    ID3D11RenderTargetView* renderTargetView_ = nullptr;
    ID3D11Texture2D* browserTexture_ = nullptr;
    ID3D11ShaderResourceView* browserTextureView_ = nullptr;
    ID3D11SamplerState* browserSampler_ = nullptr;
    ID3D11VertexShader* browserVertexShader_ = nullptr;
    ID3D11PixelShader* browserPixelShader_ = nullptr;
    ID3D11InputLayout* browserInputLayout_ = nullptr;
    ID3D11Buffer* browserVertexBuffer_ = nullptr;
    int browserTextureWidth_ = 0;
    int browserTextureHeight_ = 0;
};
