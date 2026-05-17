#ifndef SDOADX9_H
#define SDOADX9_H


#include <d3d11.h>
#include <d3d9types.h>

typedef interface ISDOADx11 ISDOADx11;
typedef ISDOADx11 *PSDOADx11, *LPSDOADx11;

MIDL_INTERFACE("7344D794-2D10-541C-F245-824F5A094B37")
ISDOADx11 : public IUnknown
{
public:
	/* 初始化d3d设备 */
	STDMETHOD_(HRESULT,Initialize)(THIS_ ID3D11Device* pDev11, IDXGISwapChain* pSwapChain, bool bHookGameWnd) PURE;	
	/* 渲染界面内部已经调用BeginScene和EndScene，确认在EndScene之后调用它 */
	STDMETHOD_(HRESULT,Render)() PURE;	
	/* 确保在BeginScene、EndScene之间调用RenderEx */
	STDMETHOD_(HRESULT,RenderEx)() PURE;		
	/* 释放d3d相关资源 */
	STDMETHOD_(HRESULT,Finalize)(THIS) PURE;
	/* 重置设备 */
	STDMETHOD_(void,OnDeviceReset)(THIS_ IDXGISwapChain* pSwapChain) PURE;
	/* 设备丢失 */
	STDMETHOD_(void,OnDeviceLost)(THIS) PURE;
	/* 传入消息 */
	STDMETHOD_(HRESULT,OnWindowProc)(THIS_ HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam, LRESULT* lResult) PURE;
};

#endif /* SDOADX9_H */