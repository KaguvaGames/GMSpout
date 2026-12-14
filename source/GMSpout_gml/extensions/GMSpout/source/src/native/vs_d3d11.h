// GMSpout: the game's Direct3D 11 device, and drawing one texture over a render target without disturbing GameMaker's state.
#pragma once

#include "vs_core.h"

#include <d3d11.h>
#include <wrl/client.h>

namespace vs::d3d
{
using Microsoft::WRL::ComPtr;

// A failed HRESULT as a Result ("CreateTexture2D failed (0x80070057)")
Result hr_fail(const char* what, HRESULT hr);

class Gfx
{
public:
    // Takes GameMaker's device and immediate context. Again with another device (it was re-created): starts over.
    Result set(ID3D11Device* dev, ID3D11DeviceContext* ctx);
    bool ready() const { return dev_ != nullptr; }
    ID3D11Device* dev() const { return dev_.Get(); }
    ID3D11DeviceContext* ctx() const { return ctx_.Get(); }
    std::string card() const;                     // the adapter's name
    unsigned generation() const { return gen_; }  // changes with the device: textures of an older one are useless

    // The texture GameMaker is drawing to (a surface), resolved when it is multisampled
    Result target_texture(ComPtr<ID3D11Texture2D>& tex, D3D11_TEXTURE2D_DESC& desc);
    // Draws `src` over the whole of `dst`. dst == nullptr: the current render target.
    Result blit(ID3D11Texture2D* src, ID3D11RenderTargetView* dst, int dst_w, int dst_h, int alpha_mode);
    // Fills `tex` (made when needed) from rows of `pitch` bytes
    Result upload(ComPtr<ID3D11Texture2D>& tex, DXGI_FORMAT fmt, int w, int h, const void* data, unsigned pitch);
    Result make_texture(ComPtr<ID3D11Texture2D>& tex, DXGI_FORMAT fmt, int w, int h, D3D11_USAGE usage, UINT bind, UINT cpu, UINT misc = 0);
    void reset();

private:
    ComPtr<ID3D11Device> dev_;
    ComPtr<ID3D11DeviceContext> ctx_;
    ComPtr<ID3D11VertexShader> vs_;
    ComPtr<ID3D11PixelShader> ps_;
    ComPtr<ID3D11Buffer> cb_;
    ComPtr<ID3D11SamplerState> point_, linear_;
    ComPtr<ID3D11RasterizerState> rs_;
    ComPtr<ID3D11BlendState> blend_;
    ComPtr<ID3D11DepthStencilState> depth_;
    ComPtr<ID3D11Texture2D> resolved_;
    unsigned gen_ = 0;
};
Gfx& gfx();

// A typed version of a typeless format
DXGI_FORMAT typed(DXGI_FORMAT f);
}  // namespace vs::d3d
