// FrameGen: D3D11 frame generation (Windows 10 2004+). F10 = quit.
#define NOMINMAX
#define WINVER 0x0A00
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <d3d11.h>
#include <dxgi1_2.h>
#include <d3dcompiler.h>
#include <powrprof.h>
#include <mmsystem.h>
#include <wrl/client.h>
#include <cstring>
#include <shellapi.h>
#include <filesystem>
#include <chrono>
#include <cstdlib>
#include <initializer_list>
#include <system_error>
using Microsoft::WRL::ComPtr;

static int OUT_FPS = 60;
static bool gameMode = true;

static const char* HLSL = R"(
Texture2D<float4> Prev : register(t0);
Texture2D<float4> Cur : register(t1);
Texture2D<float2> Motion : register(t2);
RWTexture2D<float2> MotionOut : register(u0);
RWTexture2D<float4> Out : register(u1);
SamplerState Lin : register(s0);
cbuffer C : register(b0) { float T; float3 pad; };

float Luma(float4 c) { return dot(c.rgb, float3(0.299, 0.587, 0.114)); }

float Cost(int2 p, int2 d) {
    float s = 0;
    for (int y = -3; y < 12; y += 4)
        for (int x = -3; x < 12; x += 4) {
            int2 q = p + int2(x, y);
            s += abs(Luma(Prev.Load(int3(q, 0))) - Luma(Cur.Load(int3(q + d, 0))));
        }
    return s + length(float2(d)) * 0.002;   // prefer small motion
}

[numthreads(8, 8, 1)]
void Estimate(uint3 id : SV_DispatchThreadID) {
    int2 p = int2(id.xy) * 8;
    int2 best = 0;
    float bc = Cost(p, best);
    for (int step = 32; step >= 1; step /= 2) {
        int2 center = best;
        for (int y = -1; y <= 1; y++)
            for (int x = -1; x <= 1; x++) {
                int2 d = center + int2(x, y) * step;
                float c = Cost(p, d);
                if (c < bc) { bc = c; best = d; }
            }
    }
    MotionOut[id.xy] = float2(best);
}

[numthreads(8, 8, 1)]
void Interpolate(uint3 id : SV_DispatchThreadID) {
    uint width, height; Out.GetDimensions(width, height);
    float2 size = float2(width, height);
    float2 uv = (id.xy + 0.5) / size;
    uint motionWidth, motionHeight; Motion.GetDimensions(motionWidth, motionHeight);
    float2 mw = float2(motionWidth, motionHeight);
    float2 d = Motion.SampleLevel(Lin, (id.xy + 0.5) / (mw * 8.0), 0) / size;
    float4 a = Prev.SampleLevel(Lin, uv - d * T, 0);
    float4 b = Cur.SampleLevel(Lin, uv + d * (1 - T), 0);
    float bad = saturate((length(a.rgb - b.rgb) - 0.15) * 4);
    float4 near = T < 0.5 ? Prev.SampleLevel(Lin, uv, 0) : Cur.SampleLevel(Lin, uv, 0);
    Out[id.xy] = float4(lerp(lerp(a, b, T), near, bad).rgb, 1);
}
)";

static void Check(HRESULT hr, const char* what) {
    if (FAILED(hr)) { MessageBoxA(0, what, "FrameGen error", MB_ICONERROR); ExitProcess(1); }
}

static ComPtr<ID3D11ComputeShader> Shader(ID3D11Device* dev, const char* entry) {
    ComPtr<ID3DBlob> code, err;
    Check(D3DCompile(HLSL, strlen(HLSL), 0, 0, 0, entry, "cs_5_0",
                     D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &code, &err), "Shader compile failed");
    ComPtr<ID3D11ComputeShader> cs;
    Check(dev->CreateComputeShader(code->GetBufferPointer(), code->GetBufferSize(), 0, &cs), "Shader");
    return cs;
}

struct Tex {
    ComPtr<ID3D11Texture2D> t;
    ComPtr<ID3D11ShaderResourceView> srv;
    ComPtr<ID3D11UnorderedAccessView> uav;
    void Make(ID3D11Device* dev, UINT w, UINT h, DXGI_FORMAT f, bool write) {
        D3D11_TEXTURE2D_DESC d = {};
        d.Width = w; d.Height = h; d.MipLevels = 1; d.ArraySize = 1;
        d.Format = f; d.SampleDesc.Count = 1;
        d.BindFlags = D3D11_BIND_SHADER_RESOURCE | (write ? D3D11_BIND_UNORDERED_ACCESS : 0);
        Check(dev->CreateTexture2D(&d, 0, &t), "Texture");
        Check(dev->CreateShaderResourceView(t.Get(), 0, &srv), "SRV");
        if (write) Check(dev->CreateUnorderedAccessView(t.Get(), 0, &uav), "UAV");
    }
};

static void RunEngine(HINSTANCE inst) {
    ComPtr<ID3D11Device> dev;
    ComPtr<ID3D11DeviceContext> ctx;
    Check(D3D11CreateDevice(0, D3D_DRIVER_TYPE_HARDWARE, 0, D3D11_CREATE_DEVICE_BGRA_SUPPORT,
                            0, 0, D3D11_SDK_VERSION, &dev, 0, &ctx), "D3D11 device");
    ComPtr<IDXGIDevice> dxgi; dev.As(&dxgi);
    ComPtr<IDXGIAdapter> adapter; dxgi->GetAdapter(&adapter);
    ComPtr<IDXGIOutput> output; Check(adapter->EnumOutputs(0, &output), "No monitor on this GPU");
    ComPtr<IDXGIOutput1> output1; output.As(&output1);
    ComPtr<IDXGIOutputDuplication> dup;
    Check(output1->DuplicateOutput(dev.Get(), &dup), "Screen capture failed");

    DXGI_OUTPUT_DESC od; output->GetDesc(&od);
    RECT r = od.DesktopCoordinates;
    UINT W = r.right - r.left, H = r.bottom - r.top;

    WNDCLASSA wc = {};
    wc.lpfnWndProc = DefWindowProcA; wc.hInstance = inst; wc.lpszClassName = "FrameGen";
    RegisterClassA(&wc);
    HWND game = GetForegroundWindow();
    HWND wnd = CreateWindowExA(
        WS_EX_TOPMOST | WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW,
        "FrameGen", "FrameGen", WS_POPUP, r.left, r.top, W, H, 0, 0, inst, 0);
    SetLayeredWindowAttributes(wnd, 0, 255, LWA_ALPHA);
    if (!SetWindowDisplayAffinity(wnd, 0x11)) Check(E_FAIL, "Windows 10 2004+ required");

    DXGI_SWAP_CHAIN_DESC sd = {};
    sd.BufferDesc.Width = W; sd.BufferDesc.Height = H;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.SampleDesc.Count = 1; sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.BufferCount = 1; sd.OutputWindow = wnd; sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
    ComPtr<IDXGIFactory> factory; adapter->GetParent(IID_PPV_ARGS(&factory));
    ComPtr<IDXGISwapChain> swap;
    Check(factory->CreateSwapChain(dev.Get(), &sd, &swap), "Swap chain");
    ComPtr<ID3D11Texture2D> back; swap->GetBuffer(0, IID_PPV_ARGS(&back));

    Tex prev, cur, motion, out;
    prev.Make(dev.Get(), W, H, DXGI_FORMAT_B8G8R8A8_UNORM, false);
    cur.Make(dev.Get(), W, H, DXGI_FORMAT_B8G8R8A8_UNORM, false);
    motion.Make(dev.Get(), (W + 7) / 8, (H + 7) / 8, DXGI_FORMAT_R16G16_FLOAT, true);
    out.Make(dev.Get(), W, H, DXGI_FORMAT_R8G8B8A8_UNORM, true);

    auto estimate = Shader(dev.Get(), "Estimate");
    auto interp = Shader(dev.Get(), "Interpolate");

    D3D11_BUFFER_DESC bd = { 16, D3D11_USAGE_DEFAULT, D3D11_BIND_CONSTANT_BUFFER };
    ComPtr<ID3D11Buffer> cb; Check(dev->CreateBuffer(&bd, 0, &cb), "Buffer");
    D3D11_SAMPLER_DESC smp = {};
    smp.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    smp.AddressU = smp.AddressV = smp.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    smp.MaxLOD = D3D11_FLOAT32_MAX;
    ComPtr<ID3D11SamplerState> sampler; dev->CreateSamplerState(&smp, &sampler);
    ctx->CSSetSamplers(0, 1, sampler.GetAddressOf());
    ctx->CSSetConstantBuffers(0, 1, cb.GetAddressOf());

    auto run = [&](ID3D11ComputeShader* cs, ID3D11UnorderedAccessView* uav, UINT uavSlot,
                   ID3D11ShaderResourceView* mv, UINT w, UINT h) {
        ID3D11ShaderResourceView* in[3] = { prev.srv.Get(), cur.srv.Get(), mv };
        ctx->CSSetShader(cs, 0, 0);
        ctx->CSSetUnorderedAccessViews(uavSlot, 1, &uav, 0);
        ctx->CSSetShaderResources(0, 3, in);
        ctx->Dispatch((w + 7) / 8, (h + 7) / 8, 1);
        ID3D11ShaderResourceView* none[3] = {};
        ID3D11UnorderedAccessView* nou = 0;
        ctx->CSSetShaderResources(0, 3, none);
        ctx->CSSetUnorderedAccessViews(uavSlot, 1, &nou, 0);
    };

    // Windows tuning, restored on exit
    static const GUID highPerf =
        { 0x8c5e7fda, 0xe8bf, 0x4a96, { 0x9a, 0x85, 0xa6, 0xe2, 0x3a, 0x8c, 0x63, 0x5c } };
    GUID* oldPlan = 0;
    PowerGetActiveScheme(0, &oldPlan);
    if (gameMode) PowerSetActiveScheme(0, &highPerf);
    SetPriorityClass(GetCurrentProcess(), ABOVE_NORMAL_PRIORITY_CLASS);
    timeBeginPeriod(1);

    ShowWindow(wnd, SW_SHOWNOACTIVATE);
    SetForegroundWindow(game);

    LARGE_INTEGER freq, now; QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&now);
    const LONGLONG step = freq.QuadPart / OUT_FPS;
    LONGLONG next = now.QuadPart;
    int frames = 0;
    LONGLONG arrive = 0, interval = freq.QuadPart / 30;
    float lastT = 1;

    while (!(GetAsyncKeyState(VK_F10) & 0x8000)) {
        MSG msg;
        while (PeekMessageA(&msg, 0, 0, 0, PM_REMOVE)) DispatchMessageA(&msg);

        DXGI_OUTDUPL_FRAME_INFO info;
        ComPtr<IDXGIResource> res;
        HRESULT hr = dup ? dup->AcquireNextFrame(0, &info, &res) : DXGI_ERROR_ACCESS_LOST;
        if (SUCCEEDED(hr)) {
            if (info.LastPresentTime.QuadPart) {
                ComPtr<ID3D11Texture2D> desk; res.As(&desk);
                ctx->CopyResource(prev.t.Get(), cur.t.Get());
                ctx->CopyResource(cur.t.Get(), desk.Get());
                if (++frames > 1) {
                    run(estimate.Get(), motion.uav.Get(), 0, 0, (W + 7) / 8, (H + 7) / 8);
                    LONGLONG since = info.LastPresentTime.QuadPart - arrive;
                    if (since < freq.QuadPart / 4) interval = (interval * 3 + since) / 4;
                    lastT = 0;
                }
                arrive = info.LastPresentTime.QuadPart;
            }
            dup->ReleaseFrame();
        } else if (hr == DXGI_ERROR_ACCESS_LOST) {
            dup.Reset();
            output1->DuplicateOutput(dev.Get(), &dup);
        }

        QueryPerformanceCounter(&now);
        if (frames > 1 && lastT < 1) {
            float t = float(now.QuadPart - arrive) / float(interval);
            lastT = t > 1 ? 1 : t;
            float c[4] = { lastT };
            ctx->UpdateSubresource(cb.Get(), 0, 0, c, 0, 0);
            run(interp.Get(), out.uav.Get(), 1, motion.srv.Get(), W, H);
            ctx->CopyResource(back.Get(), out.t.Get());
            swap->Present(0, 0);
        }

        next += step;
        QueryPerformanceCounter(&now);
        if (now.QuadPart > next) next = now.QuadPart;
        while (now.QuadPart < next) {
            if (next - now.QuadPart > freq.QuadPart / 500) Sleep(1);
            QueryPerformanceCounter(&now);
        }
    }

    timeEndPeriod(1);
    if (oldPlan) { PowerSetActiveScheme(0, oldPlan); LocalFree(oldPlan); }
    DestroyWindow(wnd);
}

static HWND fpsBox, modeBox;

static void CleanTemp() {
    namespace fs = std::filesystem;
    std::error_code ec;
    auto old = fs::file_time_type::clock::now() - std::chrono::hours(24);
    int n = 0;
    for (fs::directory_iterator it(fs::temp_directory_path(ec), ec), end; !ec && it != end; it.increment(ec)) {
        std::error_code e;
        if (it->is_regular_file(e) && it->last_write_time(e) < old && fs::remove(it->path(), e)) n++;
    }
    char msg[64]; wsprintfA(msg, "Removed %d old temp files.", n);
    MessageBoxA(0, msg, "Ruthless", MB_OK);
}

static void Borderless() {
    Sleep(5000);
    HWND g = GetForegroundWindow();
    MONITORINFO mi = { sizeof(mi) };
    GetMonitorInfoA(MonitorFromWindow(g, MONITOR_DEFAULTTOPRIMARY), &mi);
    RECT r = mi.rcMonitor;
    SetWindowLongPtrA(g, GWL_STYLE, WS_POPUP | WS_VISIBLE);
    SetWindowPos(g, HWND_TOP, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_FRAMECHANGED);
}

static void Open(const char* what) { ShellExecuteA(0, "open", what, 0, 0, SW_SHOW); }

static LRESULT CALLBACK Ui(HWND w, UINT m, WPARAM wp, LPARAM lp) {
    if (m == WM_DESTROY) { PostQuitMessage(0); return 0; }
    if (m != WM_COMMAND || HIWORD(wp) != BN_CLICKED) return DefWindowProcA(w, m, wp, lp);
    switch (LOWORD(wp)) {
    case 1: {
        char t[8]; GetWindowTextA(fpsBox, t, 8); OUT_FPS = std::atoi(t);
        gameMode = SendMessageA(modeBox, BM_GETCHECK, 0, 0) == BST_CHECKED;
        ShowWindow(w, SW_HIDE);
        Sleep(5000);
        RunEngine(GetModuleHandleA(0));
        ShowWindow(w, SW_SHOW);
    } break;
    case 2: Borderless(); break;
    case 3: CleanTemp(); break;
    case 4: Open("ms-settings:startupapps"); break;
    case 5: Open("ms-settings:appsfeatures"); break;
    case 6: Open("taskmgr.exe"); break;
    case 7: {
        int ms[3]; SystemParametersInfoA(SPI_GETMOUSE, 0, ms, 0);
        ms[2] = !ms[2];
        SystemParametersInfoA(SPI_SETMOUSE, 0, ms, SPIF_UPDATEINIFILE | SPIF_SENDCHANGE);
        MessageBoxA(w, ms[2] ? "Mouse acceleration ON" : "Mouse acceleration OFF", "Ruthless", MB_OK);
    } break;
    case 8: {
        DWORD v = 0, size = 4;
        RegGetValueA(HKEY_CURRENT_USER, "System\\GameConfigStore", "GameDVR_Enabled", RRF_RT_REG_DWORD, 0, &v, &size);
        v = !v;
        RegSetKeyValueA(HKEY_CURRENT_USER, "System\\GameConfigStore", "GameDVR_Enabled", REG_DWORD, &v, 4);
        MessageBoxA(w, v ? "Background recording ON" : "Background recording OFF", "Ruthless", MB_OK);
    } break;
    }
    return 0;
}

int WINAPI WinMain(HINSTANCE inst, HINSTANCE, LPSTR, int) {
    SetProcessDPIAware();
    WNDCLASSA wc = {};
    wc.lpfnWndProc = Ui; wc.hInstance = inst; wc.lpszClassName = "RuthlessUi";
    wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    wc.hCursor = LoadCursor(0, IDC_ARROW);
    RegisterClassA(&wc);
    HWND w = CreateWindowA("RuthlessUi", "Ruthless", WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_VISIBLE,
                           CW_USEDEFAULT, CW_USEDEFAULT, 380, 500, 0, 0, inst, 0);
    auto add = [&](const char* cls, const char* text, DWORD style, int y, int h, int id) {
        return CreateWindowA(cls, text, WS_CHILD | WS_VISIBLE | style, 30, y, 300, h, w, (HMENU)(INT_PTR)id, inst, 0);
    };
    add("STATIC", "Output FPS (F10 stops):", 0, 15, 20, 0);
    fpsBox = add("COMBOBOX", "", CBS_DROPDOWNLIST, 38, 250, 0);
    for (const char* f : { "30", "40", "50", "60", "90", "120", "144" })
        SendMessageA(fpsBox, CB_ADDSTRING, 0, (LPARAM)f);
    SendMessageA(fpsBox, CB_SETCURSEL, 3, 0);
    modeBox = add("BUTTON", "Game Mode (High Performance power plan)", BS_AUTOCHECKBOX, 72, 24, 0);
    SendMessageA(modeBox, BM_SETCHECK, BST_CHECKED, 0);
    const char* names[] = { "START (switch to game in 5s)", "Make game borderless (5s)", "Clean temp files",
        "Startup apps", "Uninstall apps", "Task Manager", "Toggle mouse acceleration", "Toggle background recording" };
    for (int i = 0; i < 8; i++) add("BUTTON", names[i], 0, 105 + i * 42, 34, i + 1);
    MSG msg;
    while (GetMessageA(&msg, 0, 0, 0) > 0) { TranslateMessage(&msg); DispatchMessageA(&msg); }
    return 0;
}
