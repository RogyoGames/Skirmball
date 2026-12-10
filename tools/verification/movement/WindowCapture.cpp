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
    int64_t Timestamp = 0;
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
        if (const auto version = Session.try_as<Capture::IGraphicsCaptureSession5>()) { version.MinUpdateInterval(std::chrono::milliseconds(0)); }
        Session.StartCapture();
    }

    Capture::Direct3D11CaptureFrame NextFrame()
    {
        auto Frame = Pool.TryGetNextFrame();
        if (!Frame || Frame.ContentSize().Width != Width || Frame.ContentSize().Height != Height) { return nullptr; }
        Timestamp = Frame.SystemRelativeTime().count();
        return Frame;
    }

    bool Read(unsigned char* Pixels, int X, int Y, int Columns, int Rows, size_t Capacity, int64_t Earliest = 0)
    {
        if (!Pixels || X < 0 || Y < 0 || Columns < 1 || Rows < 1 || X > Width-Columns || Y > Height-Rows ||
            size_t(Columns) * Rows * 4 > Capacity) { return false; }
        auto Frame = NextFrame();
        if (!Frame || Timestamp < Earliest) { return false; }
        auto Access = Frame.Surface().as<Windows::Graphics::DirectX::Direct3D11::IDirect3DDxgiInterfaceAccess>();
        com_ptr<ID3D11Texture2D> Texture;
        check_hresult(Access->GetInterface(__uuidof(ID3D11Texture2D),Texture.put_void()));
        D3D11_TEXTURE2D_DESC Desc{}, Prior{};
        Texture->GetDesc(&Desc);
        if (Desc.Width < unsigned(X+Columns) || Desc.Height < unsigned(Y+Rows)) { return false; }
        if (Staging) { Staging->GetDesc(&Prior); }
        if (Prior.Width != unsigned(Columns) || Prior.Height != unsigned(Rows))
        {
            Staging = nullptr;
            Desc.Width = Columns;
            Desc.Height = Rows;
            Desc.Usage=D3D11_USAGE_STAGING; Desc.BindFlags=0; Desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ; Desc.MiscFlags=0;
            check_hresult(Device->CreateTexture2D(&Desc,nullptr,Staging.put()));
        }
        const D3D11_BOX Region{unsigned(X), unsigned(Y), 0, unsigned(X+Columns), unsigned(Y+Rows), 1};
        Context->CopySubresourceRegion(Staging.get(), 0, 0, 0, 0, Texture.get(), 0, &Region);
        D3D11_MAPPED_SUBRESOURCE Mapped{};
        check_hresult(Context->Map(Staging.get(),0,D3D11_MAP_READ,0,&Mapped));
        for (int Row=0; Row<Rows; ++Row)
        {
            std::memcpy(Pixels+size_t(Row)*Columns*4,static_cast<const unsigned char*>(Mapped.pData)+size_t(Row)*Mapped.RowPitch,Columns*4);
        }
        Context->Unmap(Staging.get(),0);
        return true;
    }

    ~GameWindow()
    {
        if (Session) { Session.Close(); Session = nullptr; }
        if (Pool) { Pool.Close(); Pool = nullptr; }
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
    try { return Source->Read(Output, 0, 0, Source->Width, Source->Height, size_t(Source->Width)*Source->Height*4) ? 1 : 0; }
    catch (...) { return -1; }
}

extern "C" __declspec(dllexport) int ReadGameWindowRegion(GameWindow* Source, unsigned char* Output,
    int X, int Y, int Width, int Height, size_t Capacity)
{
    try { return Source->Read(Output, X, Y, Width, Height, Capacity) ? 1 : 0; }
    catch (...) { return -1; }
}

extern "C" __declspec(dllexport) int ReadGameWindowRegionAfter(GameWindow* Source, unsigned char* Output,
    int X, int Y, int Width, int Height, size_t Capacity, int64_t Earliest)
{
    try { return Source->Read(Output, X, Y, Width, Height, Capacity, Earliest) ? 1 : 0; }
    catch (...) { return -1; }
}

// Observe composition cadence without a synchronous GPU-to-CPU pixel transfer.
extern "C" __declspec(dllexport) int64_t ReadGameWindowTime(GameWindow* Source)
{
    try { return Source->NextFrame() ? Source->Timestamp : 0; }
    catch (...) { return -1; }
}

extern "C" __declspec(dllexport) int64_t GameWindowTimestamp(GameWindow* Source) { return Source->Timestamp; }
extern "C" __declspec(dllexport) void CloseGameWindow(GameWindow* Source) { delete Source; }
