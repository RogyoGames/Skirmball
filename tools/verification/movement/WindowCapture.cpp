// Windows Graphics Capture for one HWND. All pixels come from the selected game's D3D surface.
#include <windows.h>
#include <roapi.h>
#include <d3d11.h>
#include <windows.graphics.capture.interop.h>
#include <windows.graphics.directx.direct3d11.interop.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Graphics.Capture.h>
#include <winrt/Windows.Graphics.DirectX.Direct3D11.h>
#include <memory>
#include <cstring>

namespace Capture = winrt::Windows::Graphics::Capture;
namespace WinDx = winrt::Windows::Graphics::DirectX;
using winrt::check_hresult;
using winrt::com_ptr;

struct GameWindow
{
    struct ComApartment
    {
        HRESULT Result = RoInitialize(RO_INIT_MULTITHREADED);
        ~ComApartment() { if (SUCCEEDED(Result)) { RoUninitialize(); } }
    } Apartment;
    com_ptr<ID3D11Device> Device;
    com_ptr<ID3D11DeviceContext> Context;
    com_ptr<ID3D11Texture2D> Staging;
    Capture::Direct3D11CaptureFramePool Pool{nullptr};
    Capture::GraphicsCaptureSession Session{nullptr};
    int Width = 0;
    int Height = 0;
    explicit GameWindow(HWND Window)
    {
        if (Apartment.Result != RPC_E_CHANGED_MODE) { check_hresult(Apartment.Result); }
        check_hresult(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_HARDWARE,nullptr,D3D11_CREATE_DEVICE_BGRA_SUPPORT,
            nullptr,0,D3D11_SDK_VERSION,Device.put(),nullptr,Context.put()));
        auto Dxgi = Device.as<IDXGIDevice>();
        com_ptr<IInspectable> PlatformDevice;
        check_hresult(CreateDirect3D11DeviceFromDXGIDevice(Dxgi.get(),PlatformDevice.put()));
        auto Factory = winrt::get_activation_factory<Capture::GraphicsCaptureItem,IGraphicsCaptureItemInterop>();
        Capture::GraphicsCaptureItem Item{nullptr};
        check_hresult(Factory->CreateForWindow(Window,winrt::guid_of<Capture::GraphicsCaptureItem>(),
            winrt::put_abi(Item)));
        const auto Size = Item.Size();
        Width=Size.Width; Height=Size.Height;
        Pool = Capture::Direct3D11CaptureFramePool::CreateFreeThreaded(PlatformDevice.as<WinDx::Direct3D11::IDirect3DDevice>(),
            WinDx::DirectXPixelFormat::B8G8R8A8UIntNormalized,2,Size);
        Session=Pool.CreateCaptureSession(Item);
        Session.IsCursorCaptureEnabled(false);
        Session.StartCapture();
    }

    bool Read(unsigned char* Pixels)
    {
        auto Frame = Pool.TryGetNextFrame();
        if (!Frame || Frame.ContentSize().Width!=Width || Frame.ContentSize().Height!=Height) { return false; }
        auto Access = Frame.Surface().as<Windows::Graphics::DirectX::Direct3D11::IDirect3DDxgiInterfaceAccess>();
        com_ptr<ID3D11Texture2D> Texture;
        check_hresult(Access->GetInterface(__uuidof(ID3D11Texture2D),Texture.put_void()));
        if (!Staging)
        {
            D3D11_TEXTURE2D_DESC Desc{};
            Texture->GetDesc(&Desc);
            Desc.Usage=D3D11_USAGE_STAGING; Desc.BindFlags=0; Desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ; Desc.MiscFlags=0;
            check_hresult(Device->CreateTexture2D(&Desc,nullptr,Staging.put()));
        }
        Context->CopyResource(Staging.get(),Texture.get());
        D3D11_MAPPED_SUBRESOURCE Mapped{};
        check_hresult(Context->Map(Staging.get(),0,D3D11_MAP_READ,0,&Mapped));
        for (int Y=0; Y<Height; ++Y)
        {
            std::memcpy(Pixels+Y*Width*4,static_cast<const unsigned char*>(Mapped.pData)+Y*Mapped.RowPitch,Width*4);
        }
        Context->Unmap(Staging.get(),0);
        return true;
    }

    ~GameWindow()
    {
        if (Session) { Session.Close(); }
        if (Pool) { Pool.Close(); }
    }
};

extern "C" __declspec(dllexport) GameWindow* OpenGameWindow(HWND Window, int* Width, int* Height)
{
    try
    {
        auto Source=std::make_unique<GameWindow>(Window);
        *Width=Source->Width; *Height=Source->Height;
        return Source.release();
    }
    catch (...) { return nullptr; }
}

extern "C" __declspec(dllexport) int ReadGameWindow(GameWindow* Source,unsigned char* Output)
{
    try { return Source->Read(Output) ? 1 : 0; }
    catch (...) { return -1; }
}

extern "C" __declspec(dllexport) void CloseGameWindow(GameWindow* Source) { delete Source; }
