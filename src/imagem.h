// A imagem do app (JPEG) vira a tela da ponte. Chamar sempre da mesma thread, com o COM iniciado.
#pragma once
#include <windows.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <string>
#include <vector>
#include "ponte.h"

inline Microsoft::WRL::ComPtr<IWICImagingFactory> g_imagens;
inline void soltarImagem() { g_imagens.Reset(); }  // antes de encerrar o COM

inline bool desenharTela(const std::string& jpeg, Ponte* ponte) {
    auto& wic = g_imagens;
    if (!wic && FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic)))) return false;
    Microsoft::WRL::ComPtr<IWICStream> fluxo;
    Microsoft::WRL::ComPtr<IWICBitmapDecoder> leitor;
    Microsoft::WRL::ComPtr<IWICBitmapFrameDecode> imagem;
    Microsoft::WRL::ComPtr<IWICBitmapScaler> escala;
    Microsoft::WRL::ComPtr<IWICFormatConverter> cores;
    if (FAILED(wic->CreateStream(&fluxo)) ||
        FAILED(fluxo->InitializeFromMemory(reinterpret_cast<BYTE*>(const_cast<char*>(jpeg.data())), static_cast<DWORD>(jpeg.size()))) ||
        FAILED(wic->CreateDecoderFromStream(fluxo.Get(), nullptr, WICDecodeMetadataCacheOnDemand, &leitor)) || FAILED(leitor->GetFrame(0, &imagem)) ||
        FAILED(wic->CreateBitmapScaler(&escala)) || FAILED(escala->Initialize(imagem.Get(), TELA_L, TELA_A, WICBitmapInterpolationModeLinear)) ||
        FAILED(wic->CreateFormatConverter(&cores)) ||
        FAILED(cores->Initialize(escala.Get(), GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom)))
        return false;
    static std::vector<uint32_t> px(TELA_L * TELA_A);
    if (FAILED(cores->CopyPixels(nullptr, TELA_L * 4, TELA_L * TELA_A * 4, reinterpret_cast<BYTE*>(px.data())))) return false;
    InterlockedIncrement(&ponte->serieTela);
    memcpy(ponte->tela, px.data(), sizeof ponte->tela);
    InterlockedIncrement(&ponte->serieTela);
    return true;
}
