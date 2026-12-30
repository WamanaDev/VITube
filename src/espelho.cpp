#include "espelho.h"
#include <wincodec.h>
#include <wincrypt.h>
#include <wrl.h>
#include <cstdio>
#include <vector>

using namespace Microsoft::WRL;

static constexpr ULONGLONG ENTRE_IMAGENS_MS = 100;

static ComPtr<ICoreWebView2> g_pagina;
static Ponte* g_ponte;
static ComPtr<IWICImagingFactory> g_wic;
static bool g_ligado;
static std::wstring g_nova;    // a imagem mais nova, em base64, ainda nao usada
static ULONGLONG g_usadaEm;

static void cdp(const wchar_t* metodo, const std::wstring& parametros = L"{}") {
    if (g_pagina) g_pagina->CallDevToolsProtocolMethod(metodo, parametros.c_str(), nullptr);
}

static bool decodificar(const std::string& jpeg) {
    if (!g_wic && FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&g_wic)))) return false;
    ComPtr<IWICStream> fluxo;
    ComPtr<IWICBitmapDecoder> leitor;
    ComPtr<IWICBitmapFrameDecode> imagem;
    ComPtr<IWICBitmapScaler> escala;
    ComPtr<IWICFormatConverter> cores;
    if (FAILED(g_wic->CreateStream(&fluxo)) ||
        FAILED(fluxo->InitializeFromMemory(reinterpret_cast<BYTE*>(const_cast<char*>(jpeg.data())), static_cast<DWORD>(jpeg.size()))) ||
        FAILED(g_wic->CreateDecoderFromStream(fluxo.Get(), nullptr, WICDecodeMetadataCacheOnDemand, &leitor)) || FAILED(leitor->GetFrame(0, &imagem)) ||
        FAILED(g_wic->CreateBitmapScaler(&escala)) || FAILED(escala->Initialize(imagem.Get(), TELA_L, TELA_A, WICBitmapInterpolationModeLinear)) ||
        FAILED(g_wic->CreateFormatConverter(&cores)) ||
        FAILED(cores->Initialize(escala.Get(), GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom)))
        return false;
    static std::vector<uint32_t> px(TELA_L * TELA_A);
    if (FAILED(cores->CopyPixels(nullptr, TELA_L * 4, TELA_L * TELA_A * 4, reinterpret_cast<BYTE*>(px.data())))) return false;
    InterlockedIncrement(&g_ponte->serieTela);
    memcpy(g_ponte->tela, px.data(), sizeof g_ponte->tela);
    InterlockedIncrement(&g_ponte->serieTela);
    return true;
}

static void imagemChegou(const std::wstring& json) {
    // confirmar ja: enquanto espera, o navegador descarta as mudancas da pagina
    const size_t s = json.find(L"\"sessionId\":");
    if (s != std::wstring::npos) cdp(L"Page.screencastFrameAck", L"{\"sessionId\":" + std::to_wstring(wcstol(json.c_str() + s + 12, nullptr, 10)) + L"}");
    const size_t i = json.find(L"\"data\":\"");
    if (!g_ligado || i == std::wstring::npos) return;
    const size_t f = json.find(L'"', i + 8);
    if (f != std::wstring::npos) g_nova.assign(json, i + 8, f - i - 8);
}

void prepararEspelho(ICoreWebView2* pagina, Ponte* ponte) {
    g_pagina = pagina;
    g_ponte = ponte;
    ComPtr<ICoreWebView2DevToolsProtocolEventReceiver> r;
    EventRegistrationToken t;
    if (FAILED(pagina->GetDevToolsProtocolEventReceiver(L"Page.screencastFrame", &r))) return;
    r->add_DevToolsProtocolEventReceived(
        Callback<ICoreWebView2DevToolsProtocolEventReceivedEventHandler>([](ICoreWebView2*, ICoreWebView2DevToolsProtocolEventReceivedEventArgs* a) -> HRESULT {
            LPWSTR j = nullptr;
            if (SUCCEEDED(a->get_ParameterObjectAsJson(&j)) && j) imagemChegou(j);
            CoTaskMemFree(j);
            return S_OK;
        }).Get(), &t);
}

void espelhar(bool sim) {
    if (sim == g_ligado) return;
    g_ligado = sim;
    g_nova.clear();
    if (!sim) {
        cdp(L"Page.stopScreencast");
        cdp(L"Emulation.clearDeviceMetricsOverride");
        cdp(L"Emulation.setScrollbarsHidden", L"{\"hidden\":false}");
        InterlockedExchange(&g_ponte->serieTela, 0);
        return;
    }
    wchar_t p[200];
    swprintf_s(p, L"{\"width\":%d,\"height\":%d,\"deviceScaleFactor\":%.6f,\"mobile\":false}", CSS_L, CSS_A, static_cast<double>(TELA_L) / CSS_L);
    cdp(L"Emulation.setDeviceMetricsOverride", p);
    cdp(L"Emulation.setScrollbarsHidden", L"{\"hidden\":true}");
    cdp(L"Emulation.setFocusEmulationEnabled", L"{\"enabled\":true}");  // a janela nunca tem o foco, e sem ele a escolha nao aparece
    cdp(L"Page.enable");
    swprintf_s(p, L"{\"format\":\"jpeg\",\"quality\":75,\"maxWidth\":%d,\"maxHeight\":%d}", TELA_L, TELA_A);
    cdp(L"Page.startScreencast", p);
}

bool espelhando() { return g_ligado; }

void tiqueEspelho() {
    if (g_nova.empty() || GetTickCount64() - g_usadaEm < ENTRE_IMAGENS_MS) return;
    g_usadaEm = GetTickCount64();
    const std::wstring b64 = std::move(g_nova);
    g_nova.clear();
    const DWORD letras = static_cast<DWORD>(b64.size());
    DWORD n = 0;
    if (!CryptStringToBinaryW(b64.c_str(), letras, CRYPT_STRING_BASE64, nullptr, &n, nullptr, nullptr)) return;
    std::string jpeg(n, '\0');
    if (!CryptStringToBinaryW(b64.c_str(), letras, CRYPT_STRING_BASE64, reinterpret_cast<BYTE*>(jpeg.data()), &n, nullptr, nullptr)) return;
    if (g_ponte->app) decodificar(jpeg);
}

void tecla(const char* nome, int codigo) {
    const std::wstring n(nome, nome + strlen(nome));
    for (const wchar_t* tipo : {L"keyDown", L"keyUp"}) {
        std::wstring p = std::wstring(L"{\"type\":\"") + tipo + L"\",\"key\":\"" + n + L"\",\"code\":\"" + n +
                         L"\",\"windowsVirtualKeyCode\":" + std::to_wstring(codigo);
        if (codigo == VK_RETURN && tipo[3] == L'D') p += L",\"text\":\"\\r\"";
        cdp(L"Input.dispatchKeyEvent", p + L"}");
    }
}

void digitar(wchar_t letra) {
    if (letra == 8) return tecla("Backspace", VK_BACK);
    if (letra == 13) return tecla("Enter", VK_RETURN);
    if (letra == 27) return tecla("Escape", VK_ESCAPE);
    if (letra < 32) return;
    wchar_t p[40];
    swprintf_s(p, L"{\"text\":\"\\u%04x\"}", static_cast<unsigned>(letra));
    cdp(L"Input.insertText", p);
}
